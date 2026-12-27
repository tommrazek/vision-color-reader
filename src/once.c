/* One cold boot only. Return the original startup name before using the payload. */
#define _GNU_SOURCE
#include "paths.h"
#include <linux/loop.h>
#include <sys/ioctl.h>
#include <sys/reboot.h>
#include <sys/syscall.h>
#include <time.h>
static void event(const char *msg){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    dprintf(1,"@85 %s %lld!\n",msg,1000LL*t.tv_sec+t.tv_nsec/1000000);
}
static void off(void) __attribute__((noreturn));
static void off(void){
    event("STOP");
    sync();reboot(RB_POWER_OFF);
    for(;;)pause();
}
static int disarm(void){
    if(!profile()||!root_ok(1)||!link_is(ACTIVE,LAUNCH)||!link_is(RETURN,ORIGINAL)||!factory())return 0;
    if(mount("sysfs","/sys","sysfs",MS_RDONLY|MS_NOSUID|MS_NOEXEC|MS_NODEV,NULL))return 0;
    int known=part_layout();
    if(umount("/sys"))off();
    if(!known)return 0;
    event("VERIFIED");
    if(mount(NULL,"/",NULL,MS_REMOUNT,NULL))return 0;
    int done=root_ok(0)&&link_is(ACTIVE,LAUNCH)&&link_is(RETURN,ORIGINAL)&&
        !rename(RETURN,ACTIVE)&&flushdir("/sbin");
    sync();
    if(mount(NULL,"/",NULL,MS_REMOUNT|MS_RDONLY,NULL)||!root_ok(1))return 0;
    if(!done||!link_is(ACTIVE,ORIGINAL)||!factory())return 0;
    event("DISARMED");
    return 1;
}
/* Capture the verified image ID and the installed selector ID before pivot.
 * No writable storage, environment file or open device fd crosses exec. */
static char selection[129];
static int remember(void){
    struct stat s,root;
    unsigned char sha[32];
    int f=open(LAUNCH,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(f<0)return 0;
    int ok=!fstat(f,&s)&&!stat("/",&root)&&s.st_dev==root.st_dev&&
        S_ISREG(s.st_mode)&&s.st_nlink==1&&!s.st_uid&&!s.st_gid&&
        (s.st_mode&07777)==0500&&s.st_size>1024&&s.st_size<=65536&&
        !sha_file(f,sha,s.st_size);
    if(close(f)||!ok)return 0;
    const char *hex="0123456789abcdef";
    for(int i=0;i<64;i++){
        unsigned v=i<32?image_sum[i]:sha[i-32];
        selection[2*i]=hex[v>>4];
        selection[2*i+1]=hex[v&15];
    }
    return 1;
}

static void run(void){
    int loop=-1,attached=0,mounted=0;
    int image=open(IMAGE,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    struct stat s,root;
    if(image<0||fstat(image,&s)||stat("/",&root)||!S_ISREG(s.st_mode)||s.st_nlink!=1||
       s.st_dev!=root.st_dev||s.st_size!=LOGICAL||s.st_uid||s.st_gid||(s.st_mode&07777)!=0400||
       !bytes_ok(image,LOGICAL,image_sum)){event("REJECT");goto fail;}
    event("IMAGE");
    loop=open("/dev/loop0",O_RDONLY|O_CLOEXEC);
    if(loop<0||ioctl(loop,LOOP_SET_FD,image))goto fail;
    attached=1;
    struct loop_info64 info={0};
    if(ioctl(loop,LOOP_GET_STATUS64,&info)||!(info.lo_flags&LO_FLAGS_READ_ONLY)||
        info.lo_inode!=s.st_ino||info.lo_offset||info.lo_sizelimit)goto fail;
    if(mount("/dev/loop0","/run","ext4",MS_RDONLY|MS_NOSUID|MS_NODEV,"noload"))goto fail;
    mounted=1;
    if(lstat("/run/sbin/init",&s)||!S_ISREG(s.st_mode)||!(s.st_mode&0100)||chdir("/run"))goto fail;
    if(syscall(SYS_pivot_root,".","mnt"))goto fail;
    if(chdir("/")||umount2("/mnt",MNT_DETACH))off();
    close(loop);close(image);
    event("PIVOT");
    execl("/sbin/init","/sbin/init",selection,(char*)0);
    off();
fail:
    if(chdir("/")||(mounted&&umount("/run"))||(attached&&ioctl(loop,LOOP_CLR_FD,0)))off();
    if(loop>=0)close(loop);
    if(image>=0)close(image);
}
int main(int argc,char **argv){
    (void)argc;
    if(getpid()==1){
        event("BEGIN");
        if(disarm()&&remember())run();
        event("STOCK");
    }
    execv(ORIGINAL,argv);
    if(getpid()==1)off();
    return 1;
}
