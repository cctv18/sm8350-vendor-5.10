# SPDX-License-Identifier: GPL-2.0-only
import collections, hashlib, json, os, re, shlex, shutil, subprocess, sys
from pathlib import Path
base,manifest,avb=map(Path,sys.argv[1:4]); expected=sys.argv[4]; originals=json.loads(manifest.read_text()); log=[]
def digest(p):
    with p.open('rb') as f: return hashlib.file_digest(f,'sha256').hexdigest()
def run(label,args,rc_ok=(0,)):
    p=subprocess.run(args,text=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE,errors='replace'); log.append({'step':label,'command':list(map(str,args)),'exit':p.returncode,'stdout':p.stdout,'stderr':p.stderr})
    Path('commands.json').write_text(json.dumps(log,indent=2)+'\n')
    if p.returncode not in rc_ok: raise RuntimeError(log[-1])
    return p.stdout
assert digest(base)==expected and len(originals)==90
refdir=Path('baseline');outdir=Path('modified');refdir.mkdir();outdir.mkdir()
ref=refdir/'vendor.img';out=outdir/'vendor.img';shutil.copyfile(base,ref);ref.chmod(0o444);shutil.copyfile(ref,out)
avbc=[sys.executable,str(avb)]
info=run('baseline descriptor',avbc+['info_image','--image',str(ref)])
run('baseline AVB integrity',avbc+['verify_image','--image',str(ref)])
field=lambda k:re.search(r'^\s*'+re.escape(k)+r':\s*([^\n]+)',info,re.M)[1].strip()
assert field('Algorithm')=='NONE' and field('Flags')=='0' and field('Partition Name')=='vendor'
run('remove local footer on copy',avbc+['erase_footer','--image',str(out)])

# Inventory the entire ext4 namespace; do not assume all paths are under /lib/modules.
def scan(path):
    queue=collections.deque(['/']); rows=[]
    # debugfs ncheck accepts inode numbers; listing /lib recursively locates module staging subdirectories.
    visited=set()
    while queue:
        parent=queue.popleft()
        p=subprocess.run(['debugfs','-R','ls -p '+parent,str(path)],text=True,capture_output=True,check=True)
        if 'File not found' in p.stderr: raise RuntimeError(p.stderr)
        for line in p.stdout.splitlines():
            f=line.split('/')
            if len(f)<7 or not f[1].isdigit() or f[5] in ('.','..'): continue
            name=f[5]; path2=parent.rstrip('/')+'/'+name; mode=int(f[2],8); inode=int(f[1]);
            if mode & 0o170000==0o040000 and inode not in visited:
                visited.add(inode);queue.append(path2)
            elif mode & 0o170000 in (0o100000,0o120000) and re.search(r'\.ko(?:\.(?:xz|gz|zst|lz4|bz2))?$',name,re.I):
                rows.append((path2,name,inode,mode))
    return rows
before=scan(out)
assert len(before)>=90,(len(before),before[:5])
remove=[row for row in before if re.sub(r'\.(?:xz|gz|zst)$','',row[1]) in originals]
assert set(originals)=={re.sub(r'\.(?:xz|gz|zst)$','',row[1]) for row in remove}
assert all(re.fullmatch(r'/[A-Za-z0-9_./,+-]+',row[0]) for row in remove)
# Anchor the standard 90 pathnames to the current on-device manifest before changing their copy.
main={row[1]:row[0] for row in remove if row[0]=='/lib/modules/'+row[1]}
assert set(main)==set(originals)
for name,path in main.items():
    p=subprocess.run(['debugfs','-R','cat '+path,str(out)],capture_output=True,check=True)
    assert hashlib.sha256(p.stdout).hexdigest()==originals[name],path
Path('remove.debugfs').write_text(''.join('rm '+x[0]+'\n' for x in remove))
run('remove module files from work copy',['debugfs','-w','-f','remove.debugfs',str(out)])
remaining=scan(out)
assert not [x for x in remaining if re.sub(r'\.(?:xz|gz|zst)$','',x[1]) in originals]
assert not remaining, remaining
run('clean baseline filesystem on readonly copy',['e2fsck','-fn',str(ref)])
run('offline bookkeeping repair on disposable copy only',['e2fsck','-fp',str(out)],rc_ok=(0,1))
assert scan(out)==remaining, 'post-repair module namespace differs'
run('e2fsck read-only',['e2fsck','-fn',str(out)])
raw_before=Path('before-tree'); raw_after=Path('after-tree')
for src,dst in ((ref,raw_before),(out,raw_after)):
    dst.mkdir()
    run('extract read-only '+str(dst),['debugfs','-R','rdump / '+str(dst),str(src)])
def inventory(root):
    entries={}
    import stat
    for directory, dirs, files in os.walk(root,followlinks=False):
        for n in dirs+files:
            p=Path(directory)/n; m=p.lstat().st_mode
            ftype=stat.S_IFMT(m)
            data=os.readlink(p) if stat.S_ISLNK(m) else digest(p) if stat.S_ISREG(m) else None
            entries['/'+p.relative_to(root).as_posix()]=(m,data)
    return entries
ib,ia=inventory(raw_before),inventory(raw_after)
for row in remove:
    assert row[0] in ib and row[0] not in ia,row[0]
    del ib[row[0]]
assert ib==ia, sorted(k for k in set(ib)|set(ia) if ib.get(k)!=ia.get(k))[:40]
print('RETAINED_TREE_BYTES_AND_MODES_MATCH='+str(len(ia)),flush=True)
opts=['--image',str(out),'--partition_name','vendor','--partition_size',str(base.stat().st_size),'--hash_algorithm',field('Hash Algorithm'),'--salt',field('Salt'),'--algorithm','NONE','--block_size',field('Data Block Size').split()[0]]
fec=int(field('FEC num roots').split()[0]); opts+=['--fec_num_roots',str(fec)] if fec else ['--do_not_generate_fec']
for k,v in re.findall(r"^\s*Prop:\s*([^\s]+)\s*->\s*'([^']*)'\s*$",info,re.M): opts+=['--prop',k+':'+v]
run('regenerate local vendor descriptor',avbc+['add_hashtree_footer']+opts)
run('modified AVB integrity',avbc+['verify_image','--image',str(out)])
assert digest(base)==digest(ref)==expected and out.stat().st_size==base.stat().st_size
report={'phase':'one-time paired vendor migration; never boot a mixed pair','baseline_sha256':expected,'sha256':digest(out),'module_files_remaining':len(remaining),'removed_files':len(remove),'bytes':out.stat().st_size,'rootfs_matched_module_count':len(originals),'removed_paths':[x[0] for x in remove],'other_ko_paths':[x[0] for x in remaining],'vendor_boot_untouched':True,'retained_tree_entries_verified':len(ia)}
Path('isolation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='removed_paths'},indent=2));print('OFFLINE_VENDOR_ISOLATION_PASS')
