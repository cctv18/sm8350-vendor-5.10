from pathlib import Path
import sys,subprocess
s=Path(sys.argv[1]).read_text();out=Path(sys.argv[2]);out.mkdir(exist_ok=True)
a=s.index('static int memshare_child_probe(');z=s.index('\nstatic int memshare_',a+20);fn=s[a:z]
pre=r'''
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#define MAX_CLIENTS 10
#define GFP_KERNEL 0
#define EPROBE_DEFER 517
#define MEMSHARE_GUARD_BYTES 4096
#define DHMS_MEM_PROC_MPSS_V01 0
#define DHMS_MEM_PROC_ADSP_V01 1
#define DHMS_MEM_PROC_WCNSS_V01 2
#define dev_err(...) ((void)0)
#define dev_info(...) ((void)0)
struct device {void*of_node;};struct platform_device {struct device dev;};struct device_node{int x;};
struct memshare_child {struct device*dev;int client_id,index;bool reserved_mem;};
struct mem_blocks{unsigned int guarantee,client_request,guard_band,peripheral,init_size,client_id,size,allotted,file_created;void*virtual_addr;uintptr_t phy_addr;};
static struct mem_blocks memblock[MAX_CLIENTS];static struct memshare_child*memsh_child[MAX_CLIENTS];static struct device*memshare_dev[MAX_CLIENTS];
static struct {struct device*dev;} drv,*memsh_drv=&drv;static unsigned int num_clients;static unsigned int attrs;static int alloc_calls;
static void*devm_kzalloc(struct device*d,size_t s,int f){return calloc(1,s);}
static void platform_set_drvdata(struct platform_device*p,void*d){}
static int of_property_read_u32(void*n,const char*name,uint32_t*v){*v=0;return 0;}
static bool of_property_read_bool(void*n,const char*s){return false;}
static int of_property_read_string(void*n,const char*s,const char**v){*v="modem";return 0;}
static void*of_parse_phandle(void*n,const char*s,int i){return NULL;}
static void of_node_put(void*n){}
static int of_reserved_mem_device_init(struct device*d){return 0;}
static void of_reserved_mem_device_release(struct device*d){}
static int memshare_alloc(struct device*d,unsigned int s,struct mem_blocks*b){alloc_calls++;return 0;}
static int shared_hyp_mapping(int n){return 0;}
static int mem_share_configure_ramdump(int n){return 0;}
static void dma_free_attrs(struct device*d,int s,void*v,uintptr_t p,unsigned int a){}
static void free_client(int i){}
'''
code=pre+fn+r'''
int main(int argc,char**argv){
 struct platform_device p={0};bool orphan=!strcmp(argv[1],"orphan");
 if(orphan)memsh_drv=NULL;else num_clients=MAX_CLIENTS;
 int ret=memshare_child_probe(&p);
 printf("%s ret=%d clients=%u alloc_calls=%d\n",argv[1],ret,num_clients,alloc_calls);
 return ret!=(orphan?-EPROBE_DEFER:-ENOSPC)||alloc_calls;
}
'''
(out/'bounds.c').write_text(code);r=subprocess.run(['cc','-std=gnu11','-Werror=implicit-function-declaration','-o',str(out/'bounds'),str(out/'bounds.c')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
bad=0
for n in ['orphan','full']:
 r=subprocess.run([str(out/'bounds'),n],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);print('SCENARIO',n,'exit',r.returncode,flush=True);bad+=r.returncode!=0
sys.exit(bool(bad))
