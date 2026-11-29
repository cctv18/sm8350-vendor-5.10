from pathlib import Path
import sys,subprocess
s=Path(sys.argv[1]).read_text();out=Path(sys.argv[2]);out.mkdir(exist_ok=True)
def fn(name):
 a=s.rfind('static ',0,s.index(name));z=s.index('{',s.index(name));d=1;i=z+1
 while d:
  d+=(s[i]=='{')-(s[i]=='}');i+=1
 return s[a:i]
preamble=r'''
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#define MAX_CLIENTS 10
#define DHMS_MEM_CLIENT_INVALID 1000
#define FREE 1
#define VMID_MSS_MSA 1
#define VMID_HLOS 0
#define PERM_READ 1
#define PERM_WRITE 2
#define PERM_EXEC 4
#define MEMSHARE_GUARD_BYTES 4096
#define QMI_ERR_INTERNAL_V01 3
#define QMI_RESULT_FAILURE_V01 1
#define QMI_ERR_INVALID_ID_V01 41
#define QMI_RESULT_SUCCESS_V01 0
#define QMI_ERR_NONE_V01 0
#define MEM_FREE_GENERIC_RESP_MSG_V01 0x23
#define MEM_FREE_REQ_MAX_MSG_LEN_V01 255
#define dev_dbg(...) ((void)0)
#define dev_err(...) ((void)0)
#define dev_info(...) ((void)0)
typedef uint32_t u32;
struct device{int x;};
struct mutex{int x;};
struct qmi_handle{int x;};struct qmi_txn{int x;};struct sockaddr_qrtr{int x;};
struct qmi_response_type_v01{unsigned int result,error;};
struct mem_free_generic_req_msg_v01{unsigned int client_id,proc_id;};
struct mem_free_generic_resp_msg_v01{struct qmi_response_type_v01 resp;};
struct memshare_child{int client_id;struct device*dev;};
struct mem_blocks{unsigned int client_id,peripheral,allotted,guarantee,client_request,hyp_mapping,size,guard_band;void*virtual_addr;uintptr_t phy_addr;};
static struct mem_blocks memblock[MAX_CLIENTS];
static struct memshare_child*memsh_child[MAX_CLIENTS];
static unsigned int num_clients=1;
static struct {struct device*dev;struct mutex mem_free,mem_share;} state,*memsh_drv=&state;
static void*mem_share_svc_handle;static int mem_free_generic_resp_msg_data_v01_ei[1];
static int reclaim_rc,calls,frees,forget,response_result=-1,response_error=-1,responses;
static unsigned long attrs;
static void mutex_lock(struct mutex*m){}
static void mutex_unlock(struct mutex*m){}
static int check_client(int id,int proc,int req){return id==1&&proc==0?0:DHMS_MEM_CLIENT_INVALID;}
static int hyp_assign_phys(uintptr_t a,int s,u32*v,int n,int*d,int*p,int k){calls++;return reclaim_rc;}
static void dma_free_attrs(struct device*d,int s,void*v,uintptr_t p,unsigned long a){frees++;}
static void free_client(int i){forget++;memblock[i].hyp_mapping=0;memblock[i].allotted=0;}
static int qmi_send_response(void*h,struct sockaddr_qrtr*s,struct qmi_txn*t,int id,int n,int*ei,struct mem_free_generic_resp_msg_v01*r){responses++;response_result=r->resp.result;response_error=r->resp.error;return 0;}
'''
code=preamble+fn('handle_free_generic_req(')+r'''
int main(int argc,char**argv){
 struct device dev={0};struct memshare_child c={.client_id=1,.dev=&dev};
 struct mem_free_generic_req_msg_v01 req={.client_id=1,.proc_id=0};
 bool reject=!strcmp(argv[1],"reject"),local=!strcmp(argv[1],"local"),invalid=!strcmp(argv[1],"invalid");
 memsh_child[0]=&c;memblock[0].allotted=1;memblock[0].hyp_mapping=!local;memblock[0].size=4096;
 reclaim_rc=reject?-EIO:0;if(invalid)req.proc_id=1;
 handle_free_generic_req(NULL,NULL,NULL,&req);
 printf("%s calls=%d frees=%d forget=%d responses=%d result=%d error=%d mapped=%d\n",argv[1],calls,frees,forget,responses,response_result,response_error,memblock[0].hyp_mapping);
 if(reject)return frees||forget||response_result!=1||!memblock[0].hyp_mapping;
 if(local)return calls||frees!=1||forget!=1||response_result;
 if(invalid)return calls||frees||forget||responses!=1||response_result!=1;
 return calls!=1||frees!=1||forget!=1||response_result||memblock[0].hyp_mapping;
}
'''
(out/'actual-free.c').write_text(code);r=subprocess.run(['cc','-std=gnu11','-Werror=implicit-function-declaration','-o',str(out/'actual-free'),str(out/'actual-free.c')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
fail=0
for name in ['reject','success','local','invalid']:
 r=subprocess.run([str(out/'actual-free'),name],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);print('SCENARIO',name,'exit',r.returncode,flush=True);fail+=r.returncode!=0
print('FREE_FAILURES',fail);sys.exit(bool(fail))
