from pathlib import Path
import sys,subprocess
s=Path(sys.argv[1]).read_text();out=Path(sys.argv[2]);out.mkdir(exist_ok=True)
a=s.index('static void store_get_domain_list_response(');z=s.index('static int servreg_loc_send_msg(',a)
pre=r'''
#include <stdio.h>
#include <string.h>
#define QMI_SERVREG_LOC_NAME_LENGTH_V01 64
struct servreg_loc_entry_v01{unsigned int instance_id;char name[65];int service_data_valid,service_data;};
struct pd_qmi_client_data{struct servreg_loc_entry_v01 *domain_list;};
struct qmi_servreg_loc_get_domain_list_resp_msg_v01{unsigned int domain_list_len;struct servreg_loc_entry_v01 domain_list[32];};
static unsigned long fixture_strlcpy(char*d,const char*s,unsigned long n){unsigned long z=strlen(s);snprintf(d,n,"%s",s);return z;}
'''
main=r'''
int main(void){
 struct servreg_loc_entry_v01 entries[4]={0};struct pd_qmi_client_data pd={entries};
 struct qmi_servreg_loc_get_domain_list_resp_msg_v01 resp={.domain_list_len=2};
 resp.domain_list[0].instance_id=10;strcpy(resp.domain_list[0].name,"first");
 resp.domain_list[1].instance_id=11;strcpy(resp.domain_list[1].name,"second");
 store_get_domain_list_response(&pd,&resp,0);
 resp.domain_list[0].instance_id=12;strcpy(resp.domain_list[0].name,"third");
 resp.domain_list[1].instance_id=13;strcpy(resp.domain_list[1].name,"fourth");
 store_get_domain_list_response(&pd,&resp,2);
 printf("PAGINATION ids=%u,%u,%u,%u names=%s,%s,%s,%s\n",entries[0].instance_id,entries[1].instance_id,entries[2].instance_id,entries[3].instance_id,entries[0].name,entries[1].name,entries[2].name,entries[3].name);
 return entries[0].instance_id!=10||entries[1].instance_id!=11||entries[2].instance_id!=12||entries[3].instance_id!=13||strcmp(entries[2].name,"third");
}
'''
(out/'pagination.c').write_text(pre+s[a:z].replace('strlcpy(', 'fixture_strlcpy(')+main);r=subprocess.run(['cc','-std=gnu11','-o',str(out/'pagination'),str(out/'pagination.c')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr)
if r.returncode:sys.exit(r.returncode)
r=subprocess.run([str(out/'pagination')],capture_output=True);sys.stdout.buffer.write(r.stdout);sys.stderr.buffer.write(r.stderr);sys.exit(r.returncode)
