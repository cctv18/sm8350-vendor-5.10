from pathlib import Path
import sys,re,subprocess
s=Path(sys.argv[1]).read_text();out=Path(sys.argv[2]);out.mkdir()
count=re.search(r'#define SMEM_HOST_COUNT\s+(\d+)',s).group(1)
m=re.search(r'static int\s+qcom_smem_enumerate_partitions\(.*?\n\}',s,re.S);assert m
pre='''#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
typedef uint16_t u16;typedef uint32_t u32;
#define le16_to_cpu(x) (x)
#define le32_to_cpu(x) (x)
#define IS_ERR(x) 0
#define PTR_ERR(x) (-EINVAL)
#define dev_err(...) do {} while(0)
#define SMEM_HOST_COUNT '''+count+'''
struct smem_ptable_entry {u32 offset,size,flags;u16 host0,host1;u32 cacheline;};
struct smem_partition_header {unsigned n;};
struct smem_ptable {u32 num_entries;struct smem_ptable_entry entry[3];};
struct qcom_smem {struct smem_ptable_entry *ptable_entries[SMEM_HOST_COUNT];struct smem_partition_header *partitions[SMEM_HOST_COUNT];u32 cacheline[SMEM_HOST_COUNT];};
static struct smem_ptable table;
static struct smem_partition_header header;
static struct smem_ptable *qcom_smem_get_ptable(struct qcom_smem*p){(void)p;return &table;}
static struct smem_partition_header *qcom_smem_partition_header(struct qcom_smem*p,struct smem_ptable_entry*e,u16 a,u16 b){(void)p;(void)e;(void)a;(void)b;return &header;}
'''
test='''int main(void){
 struct qcom_smem s={0};table.num_entries=1;table.entry[0]=(struct smem_ptable_entry){.offset=4096,.size=4096,.host0=0,.host1=13,.cacheline=64};
 int r=qcom_smem_enumerate_partitions(&s,0);printf("REMOTE_HOST_13_RESULT=%d HOST_COUNT=%d\\n",r,SMEM_HOST_COUNT);
 if(r)return 1;
 memset(&s,0,sizeof(s));table.num_entries=2;table.entry[1]=table.entry[0];
 if(qcom_smem_enumerate_partitions(&s,0)!=-EINVAL)return 1;
 memset(&s,0,sizeof(s));table.num_entries=1;table.entry[0].host1=15;
 if(qcom_smem_enumerate_partitions(&s,0)!=-EINVAL)return 1;
 memset(&s,0,sizeof(s));table.entry[0].host0=2;table.entry[0].host1=13;
 if(qcom_smem_enumerate_partitions(&s,0))return 1;
 puts("PASS: host13 accepted; duplicate and out-of-range hosts rejected; unrelated host partition ignored");return 0;}
'''
(out/'partition-host.c').write_text(pre+m.group()+'\n'+test)
r=subprocess.run(['cc','-Wall','-Wextra','-Werror','-Wno-sign-compare',str(out/'partition-host.c'),'-o',str(out/'partition-host')]);sys.exit(r.returncode if r.returncode else subprocess.run([str(out/'partition-host')]).returncode)
