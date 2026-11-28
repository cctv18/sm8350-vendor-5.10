/* SPDX-License-Identifier: GPL-2.0-only */
/* Attach the vendor ramdisk module filesystem, then run the original init. */
typedef long (*sys_op)(long, long, long, long, long, long);

enum { nr_mknodat=33, nr_unlinkat=35, nr_ioctl=29, nr_openat=56,
       nr_close=57, nr_write=64, nr_exit=93, nr_execve=221 };
enum { at_cwd=-100, read_flags=0100000 | 02000000, block_mode=0060600,
       loop_set_fd=0x4c00, loop_clr_fd=0x4c01, loop_get_status64=0x4c05,
       loop_read_only=1, erofs=30 };
static const char image[] = "/mtp-modules.ext4";
static const char node[] = "/.mtp-loop0";
static char init_path[] = "/init";
struct loop_status {
    unsigned long device, inode, rdevice, offset, sizelimit;
    unsigned int number, encrypt_type, encrypt_key_size, flags;
    unsigned char file_name[64], crypt_name[64], encrypt_key[32];
    unsigned long init[2];
};
_Static_assert(sizeof(struct loop_status)==232, "unexpected loop_info64 layout");

static long setup_loop(sys_op sys)
{
    unsigned long status_mem[sizeof(struct loop_status) / sizeof(unsigned long)];
    struct loop_status *status=(struct loop_status *)(void *)status_mem;
    long backing=sys(nr_openat,at_cwd,(long)image,read_flags,0,0);
    long rc, loop;
    if (backing<0)
        return backing;
    rc=sys(nr_mknodat,at_cwd,(long)node,block_mode,7L<<8,0);
    if (rc<0)
        goto close_image;
    loop=sys(nr_openat,at_cwd,(long)node,read_flags,0,0);
    sys(nr_unlinkat,at_cwd,(long)node,0,0,0);
    if (loop<0) {
        rc=loop;
        goto close_image;
    }
    rc=sys(nr_ioctl,loop,loop_set_fd,backing,0,0);
    if (rc>=0) {
        rc=sys(nr_ioctl,loop,loop_get_status64,(long)status,0,0);
        if (rc>=0 && !(status->flags & loop_read_only))
            rc=-erofs;
        if (rc<0)
            sys(nr_ioctl,loop,loop_clr_fd,0,0,0);
    }
    sys(nr_close,loop,0,0,0,0);
close_image:
    sys(nr_close,backing,0,0,0,0);
    return rc;
}

static long chain_init(sys_op sys,char **argv,char **env)
{
    argv[0]=init_path;
    return sys(nr_execve,(long)init_path,(long)argv,(long)env,0,0);
}

#ifndef TEST_MOCK
static long arm_sys(long n,long a,long b,long c,long d,long e)
{
    register long x0 __asm__("x0")=a, x1 __asm__("x1")=b;
    register long x2 __asm__("x2")=c, x3 __asm__("x3")=d;
    register long x4 __asm__("x4")=e, x8 __asm__("x8")=n;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x1),"r"(x2),"r"(x3),"r"(x4),"r"(x8) : "memory","cc");
    return x0;
}
void start_c(unsigned long *sp);
void start_c(unsigned long *sp)
{
    char **argv=(char **)(sp+1);
    char **env=argv+sp[0]+1;
    static const char marker[]="mtp-loop-init: handoff to Android init\n";
    static const char failed[]="mtp-loop-init: module store attachment failed\n";
    if (setup_loop(arm_sys)<0) {
        arm_sys(nr_write,2,(long)failed,sizeof(failed)-1,0,0);
        arm_sys(nr_exit,125,0,0,0,0);
    }
    arm_sys(nr_write,2,(long)marker,sizeof(marker)-1,0,0);
    chain_init(arm_sys,argv,env);
    arm_sys(nr_exit,126,0,0,0,0);
}
__asm__(".text\n.globl _start\n.type _start,%function\n_start:\n mov x0,sp\n bl start_c\n brk #0\n");
#endif
