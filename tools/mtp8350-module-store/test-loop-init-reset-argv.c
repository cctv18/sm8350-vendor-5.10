#include <assert.h>
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include <linux/loop.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/sysmacros.h>
#include "loop-init.c"

static int failed_place, step, cleared, closed, handed_off;
static int backing_fd=12, loop_fd=13;
static void check(int n) { assert(++step==n); }
static long mock_sys(long n,long a,long b,long c,long d,long e) {
 (void)e;
 switch (n) {
 case nr_openat:
  assert(a==-100);
  if (!strcmp((char *)b,"/mtp-modules.ext4")) { check(1); assert(c==(0100000 | 02000000)); return failed_place==1?-ENOENT:backing_fd; }
  check(3); assert(!strcmp((char *)b,"/.mtp-loop0")); assert(c==(0100000 | 02000000)); return failed_place==3?-EPERM:loop_fd;
 case nr_mknodat:
  check(2); assert(a==-100 && !strcmp((char *)b,"/.mtp-loop0")); assert(c==(S_IFBLK|0600) && d==(long)makedev(7,0)); return failed_place==2?-EEXIST:0;
 case nr_ioctl:
  assert(a==loop_fd);
  if(b==LOOP_SET_FD) {check(4); assert(c==backing_fd); return failed_place==4?-EBUSY:0;}
  if(b==LOOP_GET_STATUS64) {check(5); if(failed_place==5)return -EIO; ((struct loop_info64 *)c)->lo_flags=failed_place==6?0:LO_FLAGS_READ_ONLY; return 0;}
  assert(b==LOOP_CLR_FD && c==0); ++cleared; return 0;
 case nr_unlinkat:
  assert(a==-100 && !strcmp((char *)b,"/.mtp-loop0") && c==0); return 0;
 case nr_close:
  assert(a==backing_fd || a==loop_fd); ++closed; return 0;
 case nr_execve:
  assert(!strcmp((char *)a,"/init") && c);
  assert(!strcmp(((char **)b)[0],"/init") && !strcmp(((char **)b)[1],"bootarg")); ++handed_off;return -EIO;
 default: assert(0); return -1;
 }
}
int main(void) {
 char initial_arg[]="/mtp-loop-init"; char *args[]={initial_arg,"bootarg",NULL}; char *env[]={"PATH=/",NULL};
 for(failed_place=0;failed_place<=6;failed_place++) {
  args[0]=initial_arg;
  step=cleared=closed=handed_off=0;
  long rc=setup_loop(mock_sys);
  const long codes[]={0,-ENOENT,-EEXIST,-EPERM,-EBUSY,-EIO,-EROFS};
  assert(rc==codes[failed_place]);
  assert(cleared==(failed_place>=5));
  assert(closed==(failed_place==1?0:(failed_place==2||failed_place==3?1:2)));
  assert(handed_off==0);
  if(!rc) { assert(chain_init(mock_sys,args,env)==-EIO && handed_off==1); }
  else assert(!strcmp(args[0],"/mtp-loop-init"));
 }
 puts("LOOP_INIT_MOCK_PASS scenarios=7 default_init_preserved=true");
}
