# SPDX-License-Identifier: GPL-2.0-only
import hashlib,json,re,subprocess,sys
from pathlib import Path
src,manifest=map(Path,sys.argv[1:]); expected=json.loads(manifest.read_text()); files=sorted(p for p in src.iterdir() if p.is_file() and not p.is_symlink()); meta={'modules.alias','modules.blocklist','modules.dep','modules.load','modules.softdep'}
assert len(expected)==90 and {p.name for p in files}==set(expected)|meta
assert all(re.fullmatch(r'[A-Za-z0-9_.-]+',p.name) for p in files)
h=lambda x:hashlib.sha256(x).hexdigest(); assert all(h((src/name).read_bytes())==value for name,value in expected.items())
# The NUL-terminated security label is set on the ext4 image itself, not on Android or on a backup.
Path('context.bin').write_bytes(b'u:object_r:vendor_file:s0\0')
names=['/']+['/'+p.name for p in files]
ops=[]
for name in names:
 ops.extend([f'ea_set -f context.bin {name} security.selinux',f'sif {name} uid 0',f'sif {name} gid 0',f'sif {name} mode '+('040755' if name=='/' else '0100644')])
Path('label.debugfs').write_text('\n'.join(ops)+'\n'); p=subprocess.run(['debugfs','-w','-f','label.debugfs','modules.ext4'],capture_output=True,check=True); Path('label.stdout').write_bytes(p.stdout); Path('label.stderr').write_bytes(p.stderr)
for name in names:
 p=subprocess.run(['debugfs','-R',f'ea_get {name} security.selinux','modules.ext4'],capture_output=True,check=True)
 assert b'u:object_r:vendor_file:s0' in p.stdout,(name,p.stdout,p.stderr)
 p=subprocess.run(['debugfs','-R','stat '+name,'modules.ext4'],capture_output=True,check=True); out=p.stdout.decode()
 assert re.search(r'User:\s+0\s+Group:\s+0',out) and re.search(r'Mode:\s+0*'+('755' if name=='/' else '644')+r'\s',out),(name,out)
 if name!='/':
  p=subprocess.run(['debugfs','-R','cat '+name,'modules.ext4'],capture_output=True,check=True)
  assert h(p.stdout)==h((src/name[1:]).read_bytes()),name
print('LABEL_AND_CONTENT_CHECK_PASS paths='+str(len(names)),flush=True)
