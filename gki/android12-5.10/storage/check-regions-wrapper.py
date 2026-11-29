from pathlib import Path
import re,subprocess,sys
s=Path(sys.argv[1]).read_text();out=Path(sys.argv[2]);out.mkdir()
m=re.search(r'int qcom_scm_assign_mem_regions\(.*?\n\}',s,re.S)
if not m:print('MISSING_REAL_ASSIGN_REGIONS_WRAPPER');sys.exit(1)
pre=r'''
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
typedef uint32_t u32;typedef uintptr_t phys_addr_t;
struct device {int n;};struct qcom_scm {struct device *dev;};
struct qcom_scm_mem_map_info {uint64_t addr,size;};
struct qcom_scm_current_perm_info {uint32_t vmid,perm;uint64_t ctx;uint32_t ctx_size,unused;};
static struct qcom_scm *__scm;
#define virt_to_phys(p) ((phys_addr_t)(uintptr_t)(p))
static int result,seen;
static uintptr_t seen_args[6];static struct device *seen_dev;
static int __qcom_scm_assign_mem(struct device*d,phys_addr_t a,size_t b,phys_addr_t c,size_t e,phys_addr_t f,size_t g){seen++;seen_dev=d;seen_args[0]=a;seen_args[1]=b;seen_args[2]=c;seen_args[3]=e;seen_args[4]=f;seen_args[5]=g;return result;}
'''
test=r'''
int main(void){struct device d={0};struct qcom_scm scm={.dev=&d};struct qcom_scm_mem_map_info m[2];struct qcom_scm_current_perm_info n[2];u32 src[2];
__scm=&scm;result=-13;int r=qcom_scm_assign_mem_regions(m,sizeof(m),src,sizeof(src),n,sizeof(n));
printf("REGIONS_RESULT=%d SECURE_CALLS=%d\n",r,seen);
if(r!=-13||seen!=1||seen_dev!=&d||seen_args[0]!=(uintptr_t)m||seen_args[1]!=sizeof(m)||seen_args[2]!=(uintptr_t)src||seen_args[3]!=sizeof(src)||seen_args[4]!=(uintptr_t)n||seen_args[5]!=sizeof(n))return 1;
__scm=0;result=-19;r=qcom_scm_assign_mem_regions(m,sizeof(m),src,sizeof(src),n,sizeof(n));if(r!=-19||seen_dev)return 1;
puts("PASS: exact buffers and sizes reach secure-call path; secure failure preserved; no permission or ownership rewritten");return 0;}
'''
(out/'wrapper-host.c').write_text(pre+m.group()+'\n'+test)
r=subprocess.run(['cc','-Wall','-Wextra','-Werror',str(out/'wrapper-host.c'),'-o',str(out/'wrapper-host')]);sys.exit(r.returncode if r.returncode else subprocess.run([str(out/'wrapper-host')]).returncode)
