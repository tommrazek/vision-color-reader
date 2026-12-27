/* The only writable namespace here is the running system filesystem.
 * The payload is supplied as a stream. No block writes, mounts, service control or restart. */
#define _GNU_SOURCE
#include "paths.h"
#include <sys/syscall.h>
#include "launcher.h"
#define AUX "/sbin/.vc85-file"
#define SAVE_REQUIRED (COST+1024L*1024+MINIMUM)
#define MUST(x) do{if(!(x)){dprintf(2,"VC85 transaction stop %d errno=%d\n",__LINE__,errno);return 1;}}while(0)
static int absent(const char *name){
    struct stat s;
    return lstat(name,&s)<0&&errno==ENOENT;
}
static long space_left(void){
    struct statvfs f;
    if(statvfs("/",&f)||f.f_frsize!=4096||f.f_favail<6||f.f_bavail>262144)return -1;
    return (long)f.f_bavail*4096;
}
static int publish_local(const char *from,const char *to,const char *folder){
    return absent(to)&&!syscall(SYS_renameat2,AT_FDCWD,from,AT_FDCWD,to,1)&&flushdir(folder);
}
static int staged(void){
    return same(IMAGE,LOGICAL,image_sum,0)&&same(LAUNCH,sizeof(loader),loader_sum,1);
}
static int read_full(int f,unsigned char *p,int n){
    while(n>0){
        ssize_t a=read(f,p,n);
        if(a<0&&errno==EINTR)continue;
        if(a<=0)return 0;
        p+=a;n-=a;
    }
    return 1;
}
static int image_copy(int src,int out){
    unsigned char data[4096],zero[4096]={0};
    long allocated=0;
    for(long pos=0;pos<LOGICAL;pos+=sizeof(data)){
        if(!read_full(src,data,sizeof(data)))return 0;
        if(memcmp(data,zero,sizeof(data))){
            allocated+=sizeof(data);
            if(allocated>COST||pwrite(out,data,sizeof(data),pos)!=sizeof(data))return 0;
        }
        if(!(pos%(1024*1024))&&space_left()<MINIMUM)return 0;
    }
    return allocated==COST&&read(src,data,1)==0&&!ftruncate(out,LOGICAL)&&!fchmod(out,0400)&&!fsync(out);
}
static int stage(int src){
    MUST(link_is(ACTIVE,ORIGINAL)&&absent(RETURN)&&absent(INVOKE)&&absent(AUX)&&absent(LAUNCH)&&
         absent(PENDING)&&absent(IMAGE)&&space_left()>=SAVE_REQUIRED);
    int f=open(PENDING,O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW|O_CLOEXEC,0600);
    MUST(f>=0);
    int copied=image_copy(src,f);
    int closed=!close(f);
    if(!copied||!closed||!same(PENDING,LOGICAL,image_sum,0)||space_left()<MINIMUM){
        /* Only remove our own exclusively created, unselected temporary file. */
        if(unlink(PENDING)==0)flushdir("/");
        return 2;
    }
    MUST(publish_local(PENDING,IMAGE,"/"));
    f=open(AUX,O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC|O_WRONLY,0600);
    MUST(f>=0);
    int saved=write(f,loader,sizeof(loader))==sizeof(loader)&&!fchmod(f,0500)&&!fsync(f);
    MUST(!close(f)&&saved&&same(AUX,sizeof(loader),loader_sum,1)&&publish_local(AUX,LAUNCH,"/sbin"));
    MUST(staged()&&factory()&&link_is(ACTIVE,ORIGINAL)&&space_left()>=MINIMUM);
    return 0;
}
static int arm(void){
    MUST(link_is(ACTIVE,ORIGINAL)&&absent(RETURN)&&absent(INVOKE)&&absent(PENDING)&&absent(AUX)&&
         space_left()>=MINIMUM&&staged()&&factory());
    MUST(!symlink(ORIGINAL,RETURN)&&!symlink(LAUNCH,INVOKE)&&flushdir("/sbin")&&
         link_is(ACTIVE,ORIGINAL)&&link_is(RETURN,ORIGINAL)&&link_is(INVOKE,LAUNCH));
    MUST(!rename(INVOKE,ACTIVE)&&flushdir("/sbin")&&link_is(ACTIVE,LAUNCH)&&
         link_is(RETURN,ORIGINAL)&&factory()&&staged());
    return 0;
}
static int cancel(void){
    MUST(link_is(ACTIVE,LAUNCH)&&link_is(RETURN,ORIGINAL)&&factory());
    MUST(!rename(RETURN,ACTIVE)&&flushdir("/sbin")&&link_is(ACTIVE,ORIGINAL));
    return 0;
}
static int remove_inactive(void){
    MUST(link_is(ACTIVE,ORIGINAL)&&factory()&&absent(PENDING)&&absent(AUX));
    if(!absent(INVOKE))MUST(link_is(INVOKE,LAUNCH)&&!unlink(INVOKE));
    if(!absent(RETURN))MUST(link_is(RETURN,ORIGINAL)&&!unlink(RETURN));
    if(!absent(LAUNCH))MUST(same(LAUNCH,sizeof(loader),loader_sum,1)&&!unlink(LAUNCH));
    MUST(flushdir("/sbin")&&link_is(ACTIVE,ORIGINAL));
    if(!absent(IMAGE))MUST(same(IMAGE,LOGICAL,image_sum,0)&&!unlink(IMAGE));
    MUST(flushdir("/")&&link_is(ACTIVE,ORIGINAL)&&factory());
    return 0;
}
static int transaction(const char *name,int src){
    umask(077);
    MUST(geteuid()==0&&profile()&&root_ok(0)&&part_layout()&&factory());
    int rc=1;
    if(!strcmp(name,"stage"))rc=stage(src);
    else if(!strcmp(name,"arm"))rc=arm();
    else if(!strcmp(name,"cancel"))rc=cancel();
    else if(!strcmp(name,"remove"))rc=remove_inactive();
    if(rc==0)dprintf(1,"VC85 %s verified %ld!\n",name,space_left());
    return rc;
}
#ifndef FIXTURE
int main(int argc,char **argv){
    MUST(argc==2&&getpid()!=1&&link_is("/proc/1/exe",ORIGINAL));
    return transaction(argv[1],0);
}
#endif
