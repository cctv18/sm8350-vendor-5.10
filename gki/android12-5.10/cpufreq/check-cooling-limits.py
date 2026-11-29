from pathlib import Path
import subprocess, sys, re, tempfile
source = Path(sys.argv[1]).read_text()
m = re.search(r'static int qcom_cpufreq_decode_limits\([^\n]*\n(?:.*\n)*?^\}', source, re.M)
if not m:
    print('FAIL: cpufreq driver does not translate downstream MAX-relative cooling maps; native binder rejects upper=0xfffffffe')
    sys.exit(1)
prelude = '#include <stdio.h>\n#include <stdint.h>\n#include <errno.h>\ntypedef uint32_t u32;\n#define THERMAL_NO_LIMIT (~0U)\n'
test = r'''
static int check(u32 in_lo, u32 in_hi, unsigned long max,
                 int want, unsigned long lo, unsigned long hi)
{
    unsigned long l = 12345, h = 23456;
    int ret = qcom_cpufreq_decode_limits(in_lo, in_hi, max, &l, &h);
    if (ret != want || (!ret && (l != lo || h != hi))) {
        printf("FAIL in=(%u,%u) max=%lu ret=%d result=(%lu,%lu) expected=%d/(%lu,%lu)\n",
               in_lo, in_hi, max, ret, l, h, want, lo, hi);
        return 1;
    }
    return 0;
}
int main(void)
{
    unsigned max;
    for (max = 0; max < 128; max++) {
        if (check(0xfffffffeU, 0xfffffffeU, max, 0, max, max) ||
            check(0xffffffffU, 0xffffffffU, max, 0, 0, max) ||
            check(0, max, max, 0, 0, max) ||
            check(0, max + 1, max, -EINVAL, 0, 0)) return 1;
        if (max > 0 && (check(0xfffffffdU, 0xfffffffeU, max, 0, max - 1, max) ||
                        check(max, 0, max, -EINVAL, 0, 0))) return 1;
    }
    if (check(12, 12, 10, -EINVAL, 0, 0)) return 1;
    puts("PASS: 128 max-state values; MAX-relative, NO_LIMIT, ordinary bounds, reversed and out-of-range rejection");
    return 0;
}
'''
directory = Path(sys.argv[2])
directory.mkdir(exist_ok=True)
c = directory / 'limits-host.c'
exe = directory / 'limits-host'
c.write_text(prelude + m.group() + '\n' + test)
r = subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror',str(c),'-o',str(exe)],capture_output=True)
sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
sys.exit(subprocess.run([str(exe)]).returncode)
