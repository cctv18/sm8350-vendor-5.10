import pathlib,re,sys,subprocess,json,os
src,tal,headers,out=map(pathlib.Path,sys.argv[1:])
out.mkdir(exist_ok=False)
def extract(p,name):
 s=p.read_text();m=re.search(r'(?m)^(?:static )?(?:void|int|uint16_t) '+name+r'\s*\(',s)
 assert m,name
 a=m.start();start=s.index('{',a);depth=0
 for j in range(start,len(s)):
  if s[j]=='{':depth+=1
  elif s[j]=='}':
   depth-=1
   if depth==0:return s[a:j+1]
 raise ValueError(name)
def header(name):return re.sub(r'(?m)^#include[^\n]*\n','', (headers/name).read_text())
preamble=r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>
#include <errno.h>
typedef int atomic_t;
typedef int spinlock_t;
typedef int wait_queue_head_t;
struct mutex { int unused; };
#define unlikely(x) (x)
#define spin_lock_irqsave(a,b) do { (b)=0; } while (0)
#define spin_unlock_irqrestore(a,b) do {} while (0)
static void debug_sink(const char *fmt,...) { (void)fmt; }
#define pr_debug debug_sink
#define pr_err debug_sink
#define pr_err_ratelimited debug_sink
#define APR_PKT_INFO debug_sink
'''
rx=preamble+header('apr.h')+header('apr_tal.h')+r'''
static struct apr_client client[APR_DEST_MAX][APR_CLIENT_MAX];
static bool apr_cf_debug=true;
static unsigned calls;
static unsigned payload_size;
static int cb(struct apr_client_data *d,void *p) {
 calls++;payload_size=d->payload_size;return 0;
}
'''+extract(src.with_name('apr_v2.c'),'apr_get_data_src')+'\n'+extract(src,'apr_cb_func')+r'''
int main(int argc,char **argv) {
 const char *c=argv[1];int len=24,want=0;size_t alloc=24;
 if(!strcmp(c,"header_only")) {len=20;alloc=20;want=1;}
 if(!strcmp(c,"valid_payload") || !strcmp(c,"short_basic")) want=1;
 if(!strcmp(c,"negative_len")) len=-1;
 if(!strcmp(c,"short_header")) {len=16;alloc=16;}
 void *buf=calloc(1,alloc);
 if(!buf)return 3;
 if(alloc>=20) {
  struct apr_hdr *h=buf;
  h->hdr_field=APR_HDR_FIELD(APR_MSG_TYPE_CMD_RSP,APR_HDR_LEN(APR_HDR_SIZE),0);
  h->pkt_size=alloc;h->src_domain=APR_DOMAIN_ADSP;h->dest_domain=APR_DOMAIN_APPS;
  h->src_svc=h->dest_svc=APR_SVC_ADSP_CORE;h->opcode=0x1292d;
  if(!strcmp(c,"short_basic"))h->opcode=APR_BASIC_RSP_RESULT;
  if(!strcmp(c,"truncated_packet"))h->pkt_size=32;
  if(!strcmp(c,"header_exceeds_frame")){h->hdr_field=0xf0;h->pkt_size=60;}
  if(!strcmp(c,"small_packet"))h->pkt_size=16;
 }
 client[APR_DEST_QDSP6][APR_CLIENT_AUDIO].svc[0].id=APR_SVC_ADSP_CORE;
 client[APR_DEST_QDSP6][APR_CLIENT_AUDIO].svc[0].fn=cb;
 if(!strcmp(c,"null_buffer")) { free(buf);buf=NULL; }
 apr_cb_func(buf,len,NULL);
 printf("case=%s callbacks=%u expected=%d payload=%u\n",c,calls,want,payload_size);
 free(buf);return calls==want?0:1;
}
'''
tx=preamble+header('apr_tal.h')+r'''
#define APR_CH_CONNECTED 1
#define APR_MAXIMUM_NUM_OF_RETRIES 2
struct rpmsg_device {void *ept;};
static int sends;
static int rpmsg_trysend(void *ept,void *buf,int len) {sends++;return 0;}
static void udelay(int n){}
'''+extract(tal,'apr_tal_write')+r'''
int main(int argc,char **argv) {
 const char *c=argv[1];int len=20,expected=-EINVAL;
 struct rpmsg_device rp={.ept=(void *)1};
 struct apr_svc_ch_dev ch={.handle=&rp,.channel_state=APR_CH_CONNECTED};
 char data[20]={0};void *p=data;
 if(!strcmp(c,"null_data"))p=NULL;
 if(!strcmp(c,"negative_write"))len=-1;
 if(!strcmp(c,"zero_write"))len=0;
 if(!strcmp(c,"large_write"))len=APR_MAX_BUF+1;
 if(!strcmp(c,"disconnected"))ch.channel_state=0;
 if(!strcmp(c,"valid_write"))expected=len;
 int rc=apr_tal_write(&ch,p,NULL,len);
 printf("case=%s rc=%d expected=%d sends=%d\n",c,rc,expected,sends);
 return rc==expected && sends==(expected>0)?0:1;
}
'''
records=[]
for name,code,cases in [('rx',rx,['null_buffer','negative_len','short_header','header_only','valid_payload','short_basic','truncated_packet','header_exceeds_frame','small_packet']),('tx',tx,['null_data','negative_write','zero_write','large_write','disconnected','valid_write'])]:
 p=out/(name+'.c');p.write_text(code)
 cc=['gcc','-std=gnu11','-O0','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-pie','-no-pie',str(p),'-o',str(out/name)]
 r=subprocess.run(cc,capture_output=True,text=True)
 records.append(dict(argv=cc,exit=r.returncode,stdout=r.stdout,stderr=r.stderr));assert r.returncode==0,r.stderr
 for c in cases:
  argv=[str(out/name),c];r=subprocess.run(argv,capture_output=True,text=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=1'))
  records.append(dict(argv=argv,exit=r.returncode,stdout=r.stdout,stderr=r.stderr));print(json.dumps(records[-1]))
(out/'command-execution.json').write_text(json.dumps(records,indent=2))
fails=sum(x['exit']!=0 for x in records);print('PACKET_BOUNDS_FAILURES',fails)
sys.exit(bool(fails))
