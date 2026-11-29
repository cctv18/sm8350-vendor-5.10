from pathlib import Path
import sys,subprocess
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir(exist_ok=True)
if 'void service_locator_sync(void)' not in s:
 print('LOCATOR_SYNC missing callback-owner drain API');sys.exit(1)
a=s.index('void service_locator_sync(void)');z=s.index('EXPORT_SYMBOL(service_locator_sync)',a)
pre='#include <stdio.h>'+chr(10)+'static void *locator_wq=(void*)1;static int drained;static void flush_workqueue(void*w){drained++;}'+chr(10)
main='int main(void){service_locator_sync();printf("LOCATOR_SYNC drained=%d'+chr(92)+'n",drained);return drained!=1;}'
(o/'sync.c').write_text(pre+s[a:z]+main);r=subprocess.run(['cc','-std=gnu11','-o',str(o/'sync'),str(o/'sync.c')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
r=subprocess.run([str(o/'sync')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);sys.exit(r.returncode)
