/* One vetted model and version. No raw device writer, boot flags or USB commands. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>
#include "package.h"
#define ORIGINAL "/sbin/init.sysvinit"
#define ACTIVE "/sbin/init"
#define LAUNCH "/sbin/vc85-once"
#define INVOKE "/sbin/.vc85-next"
#define RETURN "/sbin/.vc85-stock"
#define IMAGE "/vc85.ext4"
#define PENDING "/.vc85-stage"
#define LOGICAL (256L*1024*1024)
#define MINIMUM (32L*1024*1024)
extern int sha_file(int,unsigned char *,unsigned long);
static int bytes_ok(int f,unsigned long n,const unsigned char *expected){
    unsigned char hash[32];
    return !sha_file(f,hash,n)&&!memcmp(hash,expected,32);
}
static int same(const char *file,unsigned long len,const unsigned char *hash,int executable){
    int f=open(file,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    struct stat s,root;
    if(f<0)return 0;
    int ok=!fstat(f,&s)&&!stat("/",&root)&&s.st_dev==root.st_dev&&S_ISREG(s.st_mode)&&
       !s.st_uid&&!s.st_gid&&!(s.st_mode&0022)&&!!(s.st_mode&0100)==executable&&
       s.st_size==len&&(strcmp(file,IMAGE)||(s.st_nlink==1&&!(s.st_mode&0222)))&&bytes_ok(f,len,hash);
    close(f);
    return ok;
}
static int link_is(const char *name,const char *target){
    char label[80];
    ssize_t n=readlink(name,label,sizeof(label));
    return n==(ssize_t)strlen(target)&&!memcmp(label,target,n);
}
static int factory(void){return same(ORIGINAL,STOCK_LEN,stock_sum,1);}
static int root_ok(int ro){
    struct stat root,p,d;
    struct statvfs f;
    struct statfs st;
    return !stat("/",&root)&&!stat("/dev/mmcblk0p10",&p)&&S_ISBLK(p.st_mode)&&p.st_rdev==root.st_dev&&
        !lstat("/sbin",&d)&&S_ISDIR(d.st_mode)&&d.st_dev==root.st_dev&&!d.st_uid&&!(d.st_mode&0022)&&
        !statfs("/",&st)&&st.f_type==0xef53&&!statvfs("/",&f)&&f.f_frsize==4096&&
        f.f_blocks>=900UL*256&&f.f_blocks<=1024UL*256&&!!(f.f_flag&ST_RDONLY)==ro;
}
static int matches(int fd,off_t pos,const void *expected,size_t n){
    unsigned char buf[64];
    return n<=sizeof(buf)&&pread(fd,buf,n,pos)==(ssize_t)n&&!memcmp(buf,expected,n);
}
static int profile(void){
    struct utsname kernel;
    if(uname(&kernel)||strcmp(kernel.release,RELEASE)||strcmp(kernel.version,VERSION))return 0;
    int fd=open("/dev/mmcblk0p6",O_RDONLY|O_CLOEXEC);
    if(fd<0)return 0;
    int ok=matches(fd,512,"HW CONFIG v3.8",14)&&matches(fd,528,"\x6f\x1a",2)&&
            matches(fd,541,"\x09",1)&&matches(fd,603,"\x0a",1);
    close(fd);
    return ok;
}
static int part_layout(void){
    static const struct {const char *label,*start,*length;} table[]={
#include "measured_parts.inc"
    };
    DIR *d=opendir("/sys/class/block");
    if(!d)return 0;
    struct dirent *entry;
    int count=0;
    while((entry=readdir(d)))if(!strncmp(entry->d_name,"mmcblk0p",8))count++;
    closedir(d);
    if(count!=13||sizeof(table)/sizeof(*table)!=13)return 0;
    for(int i=0;i<13;i++){
        const char *attrs[]={"uevent","start","size"};
        const char *expect[]={table[i].label,table[i].start,table[i].length};
        for(int j=0;j<3;j++){
            char path[128],buf[1024],*line,*tail=buf;
            snprintf(path,sizeof(path),"/sys/class/block/mmcblk0p%d/%s",i+1,attrs[j]);
            int fd=open(path,O_RDONLY|O_CLOEXEC);
            if(fd<0)return 0;
            ssize_t n=read(fd,buf,sizeof(buf)-1);
            close(fd);
            if(n<=0||n>=(ssize_t)sizeof(buf)-1)return 0;
            buf[n]=0;
            while((line=strsep(&tail,"\n"))&&strcmp(line,expect[j])){}
            if(!line)return 0;
        }
    }
    return 1;
}
static int flushdir(const char *name){
    int fd=open(name,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0)return 0;
    int ok=!fsync(fd);
    return !close(fd)&&ok;
}
