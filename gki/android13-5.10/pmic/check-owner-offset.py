from pathlib import Path
import subprocess,re,sys
s=Path(sys.argv[1]).read_text();m=re.search(r'static int pmic_arb_offset_v5\(.*?\n\}',s,re.S);assert m
out=Path(sys.argv[2]);out.mkdir(exist_ok=True)
pre=r'''
#include <stdio.h>
#include <stdint.h>
#include <errno.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
enum pmic_arb_channel {PMIC_ARB_CHANNEL_OBS,PMIC_ARB_CHANNEL_RW};
struct apid_data {u8 write_ee;};
struct spmi_pmic_arb {int ee; struct apid_data apid_data[64];};
static int pmic_arb_ppid_to_apid_v5(struct spmi_pmic_arb *p,u16 ppid)
{(void)p;return ppid==0x389 ? 33 : -ENODEV;}
#define dev_err(...) do {} while(0)
'''
test=r'''
int main(void)
{
 struct spmi_pmic_arb p={.ee=0}; p.apid_data[33].write_ee=2;
 int obs=pmic_arb_offset_v5(&p,3,0x8946,PMIC_ARB_CHANNEL_OBS);
 int denied=pmic_arb_offset_v5(&p,3,0x8946,PMIC_ARB_CHANNEL_RW);
 printf("FOREIGN_EE_READ_OFFSET=%d FOREIGN_EE_WRITE=%d EXPECTED_WRITE=%d\n",obs,denied,-EPERM);
 if(obs!=0x80*33 || denied!=-EPERM)return 1;
 p.apid_data[33].write_ee=0;
 if(pmic_arb_offset_v5(&p,3,0x8946,PMIC_ARB_CHANNEL_RW)!=0x10000*33)return 1;
 if(pmic_arb_offset_v5(&p,3,0x8846,PMIC_ARB_CHANNEL_RW)!=-ENODEV)return 1;
 puts("PASS: foreign writes rejected before MMIO; observer reads and owned writes retain original offsets; missing PPID fails");return 0;
}
'''
(out/'owner-host.c').write_text(pre+m.group()+'\n'+test)
r=subprocess.run(['cc','-Wall','-Wextra','-Werror',str(out/'owner-host.c'),'-o',str(out/'owner-host')])
sys.exit(r.returncode if r.returncode else subprocess.run([str(out/'owner-host')]).returncode)
