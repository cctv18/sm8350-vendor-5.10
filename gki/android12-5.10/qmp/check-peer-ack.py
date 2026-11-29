from pathlib import Path
import re,subprocess,sys
s=Path(sys.argv[1]).read_text();o=Path(sys.argv[2]);o.mkdir()
m=re.search(r'static void init_mcore_state\(.*?\n\}',s,re.S);assert m
pre=r"""
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>
typedef uint32_t u32;
#define QMP_MBOX_LINK_UP 0x0000ffffu
#define QMP_MBOX_LINK_DOWN 0xffff0000u
#define QMP_MBOX_CH_DISCONNECTED 0xffff0000u
struct channel_desc {u32 link_state,link_state_ack,ch_state,ch_state_ack,mailbox_size,mailbox_offset;};
struct mbox_desc {u32 magic,version,features;struct channel_desc ucore,mcore;u32 reserved;};
struct qmp_mbox {void *desc;u32 mcore_mbox_size,mcore_mbox_offset;};
static void memcpy32_toio(void*d,void*s,size_t n){memcpy(d,s,n);}
static void iowrite32(u32 v,void*p){*(u32*)p=v;}
"""
test=r"""
int main(void){struct mbox_desc d={0};struct qmp_mbox m={.desc=&d,.mcore_mbox_size=96,.mcore_mbox_offset=128};
d.mcore.link_state_ack=QMP_MBOX_LINK_UP;d.mcore.ch_state_ack=QMP_MBOX_LINK_UP;init_mcore_state(&m);
printf("QMP_REINIT link=%08x peer_link_ack=%08x channel=%08x peer_channel_ack=%08x size=%u offset=%u\n",d.mcore.link_state,d.mcore.link_state_ack,d.mcore.ch_state,d.mcore.ch_state_ack,d.mcore.mailbox_size,d.mcore.mailbox_offset);
return d.mcore.link_state_ack!=QMP_MBOX_LINK_UP||d.mcore.ch_state_ack!=QMP_MBOX_LINK_UP||d.mcore.link_state!=QMP_MBOX_LINK_UP||d.mcore.mailbox_size!=96||d.mcore.mailbox_offset!=128;}
"""
(o/'check.c').write_text(pre+m.group()+'\n'+test);r=subprocess.run(['cc','-Wall','-Wextra','-Werror','-Wno-unused-function',str(o/'check.c'),'-o',str(o/'check')]);sys.exit(r.returncode if r.returncode else subprocess.run([str(o/'check')]).returncode)
