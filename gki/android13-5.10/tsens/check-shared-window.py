from pathlib import Path
import subprocess, sys, re
s=Path(sys.argv[1]).read_text()
m=re.search(r'static void tsens_merge_window\([^\n]*\n(?:.*\n)*?^\}',s,re.M)
if not m:
 print('FAIL: no vendor per-zone shared-sensor window aggregation; last-zone-wins would overwrite earlier IRQ thresholds')
 sys.exit(1)
out=Path(sys.argv[2]);out.mkdir(exist_ok=True)
c=out/'window-host.c';exe=out/'window-host'
pre='#include <stdio.h>\n#include <limits.h>\n'
test=r'''
int main(void)
{
    int lo=INT_MIN, hi=INT_MAX;
    tsens_merge_window(10000, 70000, &lo, &hi);
    tsens_merge_window(20000, 60000, &lo, &hi);
    tsens_merge_window(INT_MIN, INT_MAX, &lo, &hi);
    if (lo!=20000 || hi!=60000) return 1;
    lo=INT_MIN; hi=INT_MAX;
    tsens_merge_window(INT_MIN, INT_MAX, &lo, &hi);
    if (lo!=INT_MIN || hi!=INT_MAX) return 1;
    tsens_merge_window(-20000, -10000, &lo, &hi);
    if(lo!=-20000 || hi!=-10000) return 1;
    lo=INT_MIN;hi=INT_MAX;
    tsens_merge_window(20000, 60000, &lo, &hi);
    tsens_merge_window(10000, 70000, &lo, &hi);
    if(lo!=20000 || hi!=60000) return 1;
    puts("PASS: shared-sensor windows use maximum low/minimum high; order independent, sentinel and negative-temperature cases");
    return 0;
}
'''
c.write_text(pre+m.group()+'\n'+test)
r=subprocess.run(['cc','-Wall','-Wextra','-Werror',str(c),'-o',str(exe)])
sys.exit(r.returncode if r.returncode else subprocess.run([str(exe)]).returncode)
