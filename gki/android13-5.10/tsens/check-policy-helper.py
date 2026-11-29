from pathlib import Path
import subprocess,sys
helper=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]);out.mkdir()
failed=[]
for label,kind in [('valid','valid'),('invalid','invalid'),('no-zones','empty'),('missing-dt','missing-dt'),('missing-sys','missing-sys')]:
 root=out/label;root.mkdir();sysroot=root/'sys';dt=root/'dt'
 if kind!='missing-sys':(sysroot/'class/thermal').mkdir(parents=True)
 if kind!='missing-dt':dt.mkdir()
 if kind in ['valid','invalid']:
  zone=sysroot/'class/thermal/thermal_zone0';zone.mkdir();(zone/'type').write_text('cpu-test\n');(zone/'policy').write_text('step_wise\n');node=dt/'cpu-test';node.mkdir();(node/'thermal-governor').write_bytes(b'user_space\0' if kind=='valid' else b'unknown_governor\0')
 r=subprocess.run(['sh',str(helper),str(sysroot),str(dt)],capture_output=True)
 (root/'stdout').write_bytes(r.stdout);(root/'stderr').write_bytes(r.stderr);(root/'exit').write_text(str(r.returncode)+'\n')
 expect=0 if kind=='valid' else 1
 print(label+' actual_exit='+str(r.returncode)+' expected='+str(expect)+' stdout='+repr(r.stdout)+' stderr='+repr(r.stderr))
 if r.returncode!=expect:failed.append(label)
 if kind=='valid' and (sysroot/'class/thermal/thermal_zone0/policy').read_text().strip()!='user_space':failed.append('policy-readback')
print('FAILED='+','.join(failed));sys.exit(1 if failed else 0)
