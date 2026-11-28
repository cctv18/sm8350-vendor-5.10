# SPDX-License-Identifier: GPL-2.0-only
import gzip, hashlib, io, json, re, stat, struct, subprocess, sys
from pathlib import Path
base,boot,wrapper_file,carrier_file,avb,iso_file,iso_image=map(Path,sys.argv[1:]);
sbase='be43ee27665ce3d0e97a4d853d1c89b30df3bafa5610762addb7fc1dab0efd84'
sboot='3eecb2899757488464f24d0445c4834cb0b27c4e1b469185f0356afe93498602'
iso=json.loads(iso_file.read_text())
h=lambda b:hashlib.sha256(b).hexdigest()
def sha(p):
 with p.open('rb') as f: return hashlib.file_digest(f,'sha256').hexdigest()
def require(c,msg):
 if not c: raise RuntimeError(msg)
log=[]
def run(label,*argv):
 p=subprocess.run(argv,text=True,capture_output=True)
 log.append(dict(step=label,command=list(map(str,argv)),exit=p.returncode,stdout=p.stdout,stderr=p.stderr))
 Path('commands.json').write_text(json.dumps(log,indent=2)+'\n')
 require(p.returncode==0,log[-1]);return p.stdout
pad=lambda k,a:(k+a-1)&-a
def split(im):
 magic,v,pg,_,_,sz=struct.unpack_from('<8s5I',im)
 hsz,ds=struct.unpack_from('<II',im,2096); e=pg+sz; d=pad(e,pg); z=d+ds; end=pad(z,pg)
 m,ma,mi,orig,off,n=struct.unpack_from('>4sIIQQQ',im,len(im)-64)
 require((magic,v,pg,hsz)==(b'VNDRBOOT',3,4096,2112) and (m,ma,mi)==(b'AVBf',1,0),'vendor_boot layout differs')
 require(end<=orig<=off<off+n<=len(im)-64 and not any(im[e:d]+im[z:orig]),'vendor_boot footer or padding differs')
 return im[:pg],im[pg:e],im[d:z],im[end:orig]
def read_newc(raw):
 rows={}; pos=0
 while True:
  at=pos; hdr=raw[at:at+110]; require(hdr[:6] in (b'070701',b'070702') and len(hdr)==110,'bad CPIO header')
  fields=tuple(int(hdr[i:i+8],16) for i in range(6,110,8)); n=fields[11]; name=raw[at+110:at+110+n];require(n>1 and name.endswith(b'\0'),'bad CPIO name')
  name=name[:-1].decode().removeprefix('./'); start=pad(at+110+n,4); end=start+fields[6]; pos=pad(end,4)
  require(pos<=len(raw),'bad CPIO extent')
  if name=='TRAILER!!!':
   require(not any(raw[pos:]) and fields[6]==0,'bad CPIO end'); return rows
  require(name not in rows and not name.startswith('/') and '..' not in name.split('/'),'bad or duplicate CPIO path')
  rows[name]=(fields,raw[start:end],raw[at:pos])
def entry(name,data,mode,ino,template=None):
 label=name.encode()+b'\0'; f=list(template or (ino,mode,0,0,1,0,0,0,0,0,0,0,0))
 f[6]=len(data);f[11]=len(label);f[12]=0
 head=b'070701'+b''.join(f'{x:08x}'.encode() for x in f)+label
 return head+b'\0'*(-len(head)%4)+data+b'\0'*(-len(data)%4)
require(iso['module_files_remaining']==0 and iso['removed_files']==90 and iso['sha256']==sha(iso_image),'isolation pair identity differs')
require(sha(base)==sbase and sha(boot)==sboot,'pristine boot hashes differ')
wrapper=wrapper_file.read_bytes(); carrier=carrier_file.read_bytes()
require(h(wrapper)=='3d0744fb446d2ec004b673a9678d1c6494b6f29f266d30f8c7696d4ab01f8ac3' and len(carrier)==72*1024*1024,'wrapper or module carrier identity differs')
orig=base.read_bytes(); header,rd,dtb,tail=split(orig); rows=read_newc(gzip.decompress(rd))
require(rows['lib/modules/modules.load'][1].splitlines()==[b'msm_drm.ko'] and {k for k in rows if k.endswith('.ko')}=={'lib/modules/msm_drm.ko'},'first-stage DRM scope changed')
bootimg=boot.read_bytes();ks,gs=struct.unpack_from('<II',bootimg,8); go=4096+pad(ks,4096); gen=read_newc(gzip.decompress(bootimg[go:go+gs]));require('init' in gen and gen['init'][1][:4]==b'\x7fELF','original init missing')
require(not {'mtp-loop-init','mtp-modules.ext4'} & (set(gen)|set(rows)),'carrier or wrapper path collision')
# Preserve every other vendor ramdisk record verbatim; the early DRM records are not touched.
fstabs=('first_stage_ramdisk/fstab.default','first_stage_ramdisk/fstab.emmc'); edits={}; line=b'/dev/block/loop0 /vendor/lib/modules ext4 ro,nosuid,nodev,noexec first_stage_mount\n'
for name in fstabs:
 fields,data,_=rows[name]
 matches=list(re.finditer(rb'(?m)^vendor\s+/vendor\s+ext4[^\n]*\n',data))
 require(len(matches)==1 and b'/vendor/lib/modules' not in data,'unexpected input fstab: '+name)
 i=matches[0].end(); edits[name]=data[:i]+line+data[i:]
archive=io.BytesIO()
for name,(fields,data,raw) in rows.items(): archive.write(entry(name,edits[name],0,0,fields) if name in edits else raw)
ino=max(v[0][0] for v in rows.values())+1
archive.write(entry('mtp-loop-init',wrapper,stat.S_IFREG|0o755,ino))
archive.write(entry('mtp-modules.ext4',carrier,stat.S_IFREG|0o400,ino+1))
archive.write(entry('TRAILER!!!',b'',0,0))
updated=archive.getvalue(); packed=gzip.compress(updated,compresslevel=9,mtime=0)
# rdinit selects the loop preparation entrypoint; init=/init and Magisk remain unmodified.
new_header=bytearray(header); cmd=header[28:2076].split(b'\0',1)[0];require(b'rdinit=' not in cmd and b'\0' not in cmd,'boot command already sets rdinit')
cmd+=b' rdinit=/mtp-loop-init'; require(len(cmd)<2048,'vendor command line full')
new_header[28:2076]=cmd.ljust(2048,b'\0');struct.pack_into('<I',new_header,24,len(packed))
q=Path('before');q.mkdir(); (q/'vendor_boot.img').write_bytes(orig)
a=(sys.executable,str(avb)); info=run('baseline metadata',*a,'info_image','--image',str(q/'vendor_boot.img'))
run('baseline AVB integrity',*a,'verify_image','--image',str(q/'vendor_boot.img'))
field=lambda k:re.search(r'^\s*'+re.escape(k)+r':\s*([^\n]+)',info,re.M)[1].strip()
require(tuple(map(field,('Algorithm','Flags','Rollback Index','Partition Name','Hash Algorithm')))==('NONE','0','0','vendor_boot','sha256'),'unexpected baseline AVB profile')
padded=lambda b:b+b'\0'*(-len(b)%4096)
body=bytes(new_header)+padded(packed)+padded(dtb)+tail
require(len(body)<len(orig)-65536,'candidate cannot fit partition')
out=Path('vendor_boot.img');out.write_bytes(body)
args=[]
for k,v in re.findall(r"^\s*Prop:\s*([^\s]+)\s*->\s*'([^']*)'\s*$",info,re.M):args+=['--prop',k+':'+v]
run('candidate AVB footer',*a,'add_hash_footer','--image',str(out),'--partition_name','vendor_boot','--partition_size',str(len(orig)),'--hash_algorithm','sha256','--salt',field('Salt'),'--algorithm','NONE',*args)
run('candidate AVB integrity',*a,'verify_image','--image',str(out))
ch,cr,cd,ct=split(out.read_bytes());require(ch==new_header and cr==packed and cd==dtb and ct==tail,'candidate structural readback mismatch')
rr=read_newc(gzip.decompress(cr)); require(set(rr)==set(rows)|{'mtp-loop-init','mtp-modules.ext4'},'candidate CPIO inventory differs'); require(all(rr[k][2]==v[2] for k,v in rows.items() if k not in edits),'retained entries differ')
require(all(rr[k][1]==v for k,v in edits.items()) and rr['mtp-loop-init'][1]==wrapper and rr['mtp-modules.ext4'][1]==carrier,'candidate payload readback differs')
require(sha(base)==sbase and sha(boot)==sboot,'original backups changed')
report={'status':'offline rebuilt pair; verify its actual flashed readback before claiming board results','vendor_boot_sha256':sha(out),'vendor_sha256':iso['sha256'],'vendor_module_files':0,'carrier_module_files':90,'boot_sha256':sboot,'baseline_vendor_boot_sha256':sbase,'baseline_vendor_sha256':iso['baseline_sha256'],'vendor_boot_length':out.stat().st_size,'combined_initrd_length':gs+len(packed),'fstab_record':line.decode().strip(),'boot_arg':'rdinit=/mtp-loop-init','first_stage_modules':['msm_drm.ko'],'storage_layout':'read-only labeled ext4 from vendor_boot; only use with attested zero-module vendor','requires_paired_flash':True}
Path('pair.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));print('STAGE54_PAIR_OFFLINE_PACKAGING_PASS')
