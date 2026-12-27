#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/resource.h>
#include "fat_check.h"
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "panel85.h"

#define DATA "/mnt/onboard"
#define WAVE "/data/init_bin"

extern void initial_ids(int,char **);
extern int select_next(void);
static int explicit_stop,arm_on_exit;
static int mounted, waveform;
static pid_t display;
static long ms(void){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (long)t.tv_sec*1000+t.tv_nsec/1000000;
}
static void shutdown_guest(int restart) __attribute__((noreturn));
static void shutdown_guest(int restart){
    if(display>0){
        kill(display,SIGTERM);
        for(int i=0;i<20;i++){
            if(waitpid(display,NULL,WNOHANG)!=0){display=0;break;}
            usleep(50000);
        }
        if(display>0){
            arm_on_exit=0;
            kill(display,SIGKILL);
        }
    }
    sync();
    int d=mounted?umount(DATA):0,w=waveform?umount(WAVE):0;
    sync();
    printf("VC STOP data_umount=%d waveform_umount=%d request=%s\n",d,w,restart?"restart":"poweroff");
    if(arm_on_exit && !mounted && !d && !w && !restart){
        int selected=select_next();
        printf("VC NEXT %s\n",selected?"zen":"unconfirmed");
    }else puts("VC NEXT stock");
    reboot(RB_POWER_OFF);
    for(;;)pause();
}
static int readfile(const char *p,char *b,size_t n){
    int fd=open(p,O_RDONLY|O_CLOEXEC);
    if(fd<0)return -1;
    ssize_t m=read(fd,b,n-1);close(fd);
    if(m<1)return -1;
    b[m]=0;
    if(b[m-1]=='\n')b[--m]=0;
    return m;
}
static int contains(const char *p,const char *pattern){
    char buf[2048];
    return readfile(p,buf,sizeof(buf))>0 && strstr(buf,pattern);
}
static int verify(int check){
    pid_t pid=fork();
    if(pid==0){
        if(check)execl("/bin/busybox","busybox","sha256sum","-c","/etc/manifest.sha256",NULL);
        else execl("/bin/busybox","busybox","sha256sum","/etc/manifest.sha256",NULL);
        _exit(77);
    }
    if(pid<0)return -1;
    for(int i=0;i<150;i++){
        int status=0;
        int ret=waitpid(pid,&status,WNOHANG);
        if(ret==pid)return status;
        if(ret<0)return -1;
        usleep(50000);
    }
    kill(pid,SIGKILL);
    return -1;
}
#include "model.h"
#include <dirent.h>
#include <sys/sysmacros.h>
#include "route.h"
/* Included by the guest supervisor. Retain the original layout and identity checks. */
#define root_readonly original_p10_check
#include "measured.h"
#undef root_readonly
static int root_readonly(const char *stage){
    struct stat s,loop,p;
    struct statvfs v;
    char backing[160]={0};
    (void)original_p10_check;
    if(stat("/",&s)||stat("/dev/loop0",&loop)||!S_ISBLK(loop.st_mode)||s.st_dev!=loop.st_rdev||
       stat("/dev/mmcblk0p10",&p)||s.st_dev==p.st_rdev||statvfs("/",&v)||!(v.f_flag&ST_RDONLY)||
       !contains("/proc/mounts","/dev/loop0 / ext4 ro,")||contains("/proc/self/mountinfo"," 179:10 ")||
       !contains("/sys/block/loop0/ro","1")||!access("/usr/local/Kobo",F_OK)||
       readfile("/sys/block/loop0/loop/backing_file",backing,sizeof(backing))<=0||
       strcmp(backing,"/vc85.ext4")){
        printf("R83B BLOCK stage=%s backing=%s\n",stage,backing);
        return 0;
    }
    printf("R83B ROOT %s loop0 ext4 ro p10_hidden=1 backing=%s\n",stage,backing);
    return 1;
}

/* Included only in the candidate's new PID 1 after the stock name is restored. */
static void startup_id(const char *id){
    printf("VC85 INIT %s pid=%d ms=%ld\n",id,getpid(),ms());
}
static int identity(void){
    struct utsname kernel;
    unsigned char hw[604];
    int fd=open("/dev/mmcblk0p6",O_RDONLY|O_CLOEXEC);
    if(fd<0)return 0;
    int ok=read(fd,hw,sizeof(hw))==sizeof(hw)&&!memcmp(hw+512,"HW CONFIG v3.8",14)
        && hw[528]==111 && hw[529]==26 && hw[541]==9 && hw[603]==10;
    close(fd);
    if(!ok||uname(&kernel)||strcmp(kernel.release,RELEASE)||strcmp(kernel.version,VERSION)||
       !contains("/proc/device-tree/model","E70T00")||!contains("/proc/cmdline","root=/dev/mmcblk0p10")||
       !contains("/sys/class/block/mmcblk0p10/uevent","PARTNAME=system_a"))return 0;
    puts("VC85 MEASURED E70T00 profile=09");
    return 1;
}
#define SEAL DATA "/.vc85/starting"
static const char *userdata="/dev/mmcblk0p12";

static int volume_free(void){
    struct stat s;
    if(mounted || stat(userdata,&s) || !S_ISBLK(s.st_mode) ||
       !contains("/sys/class/block/mmcblk0p12/uevent","PARTNAME=userdata"))return 0;
    FILE *f=fopen("/proc/self/mountinfo","r");
    if(!f)return 0;
    char *line=NULL;
    size_t size=0;
    unsigned ma,mi;
    while(getline(&line,&size,f)>0){
        if(sscanf(line,"%*u %*u %u:%u",&ma,&mi)!=2 || makedev(ma,mi)==s.st_rdev)break;
    }
    int ok=feof(f)&&!ferror(f);
    free(line);fclose(f);
    return ok;
}
static int usb_check_declined;
/* Keep both output streams together and away from the kernel console.
 * /run is private tmpfs. Bound even a corrupt volume's diagnostic output. */
static int check_books(int log){
    pid_t check=fork();
    if(!check){
        const struct rlimit cap={16384,16384};
        if(setrlimit(RLIMIT_FSIZE,&cap) || dup2(log,STDOUT_FILENO)<0 ||
           dup2(log,STDERR_FILENO)<0 || setenv("LC_ALL","C",1))_exit(127);
        close(log);
        execl("/usr/bin/fsck.fat","fsck.fat","-n",userdata,NULL);
        _exit(127);
    }
    if(check<0)return -1;
    for(int i=0;i<1200;i++){
        int status;
        pid_t ended=waitpid(check,&status,WNOHANG);
        if(ended<0 && errno!=EINTR)return -1;
        if(ended!=check){usleep(50000);continue;}
        printf("VC FAT check-only status=%d\\n",status);
        if(!WIFEXITED(status))return -1;
        int code=WEXITSTATUS(status);
        if(!code)return 0;
        char report[256];
        struct stat st;
        if(!fstat(log,&st) && st.st_size>0 && st.st_size<(off_t)sizeof(report) &&
           pread(log,report,sizeof(report),0)==st.st_size &&
           stale_free_count(code,report,(size_t)st.st_size)){
            puts("VC FAT stale free count only");
            return 0;
        }
        usb_check_declined=code==1;
        return -1;
    }
    kill(check,SIGKILL);waitpid(check,NULL,0);return -1;
}
static int open_books(void){
    usb_check_declined=0;
    if(!volume_free())return -1;
    char name[]="/run/fat-check-XXXXXX";
    int log=mkstemp(name);
    if(log<0)return -1;
    int failed=unlink(name) || log<=STDERR_FILENO || check_books(log);
    if(close(log) || failed || !volume_free() ||
       /* Never pass usefree. The kernel must compute free space from the FAT. */
       mount(userdata,DATA,"vfat",MS_NOATIME|MS_NODEV|MS_NOSUID|MS_NOEXEC,"utf8"))return -1;
    mounted=1;
    puts("VC DATA mounted");
    return 0;
}
static int close_books(void){
    sync();
    for(int i=0;i<50;i++){
        int status;
        pid_t child;
        while((child=waitpid(-1,&status,WNOHANG))>0)if(child==display)display=0;
        if(!umount(DATA)){
            mounted=0;
            printf("VC DATA released retries=%d\n",i);
            return 0;
        }
        if(errno!=EBUSY)break;
        usleep(100000);
    }
    puts("VC DATA busy, export blocked");
    return -1;
}
#include "face85.h"
#define GADGET "/sys/kernel/config/usb_gadget/vc"
#define FUNC GADGET "/functions/mass_storage.0"
#define MEDIA FUNC "/lun.0/file"
static int attr(const char *path,const char *value){
    int f=open(path,O_WRONLY|O_CLOEXEC);
    if(f<0){perror(path);return -1;}
    ssize_t n=write(f,value,strlen(value));
    close(f);
    return n==(ssize_t)strlen(value)?0:-1;
}
static int single_controller(char *name) {
    DIR *d=opendir("/sys/class/udc");
    if(!d)return -1;
    int count=0;
    struct dirent *entry;
    while((entry=readdir(d))){
        if(entry->d_name[0]=='.')continue;
        if(++count>1 || strlen(entry->d_name)>=64){count=-1;break;}
        strcpy(name,entry->d_name);
    }
    closedir(d);
    return count==1?0:-1;
}
static void pixel(int x,int y,int grey){
    if((unsigned)x>=1264||(unsigned)y>=1680)return;
    map[y*stride+x]=grey;
}
static int width(int size,const char *s){
    int n=0;
    for(;*s;s++)if(*s>=32&&*s<127)n+=glyphs[size][*s-32].advance;
    return n;
}
static void text(int x,int y,int size,int invert,const char *s){
    if(x<0)x=1264+x-width(size,s);
    for(;*s;s++){
        if(*s<32||*s>=127)continue;
        struct glyph *g=&glyphs[size][*s-32];
        for(int j=0;j<g->h;j++)for(int i=0;i<g->w;i++){
            int v=g->alpha[j*g->w+i];
            if(v)pixel(x+g->l+i,y-g->t+j,invert?v:255-v);
        }
        x+=g->advance;
    }
}
/* Included after the configfs and panel helpers. Storage is owned by either
 * the host or Zen. No filesystem repair, raw writes, or boot selection here. */
static int lun_empty(void){
    char b[128];
    int fd=open(MEDIA,O_RDONLY|O_CLOEXEC);
    if(fd<0)return -1;
    int n=read(fd,b,sizeof(b)-1);
    close(fd);
    if(n<0)return -1;
    b[n]=0;
    return (int)(strspn(b," \t\r\n")== (size_t)n);
}
static int usb_message(const char *title,const char *one,const char *two,const char *three){
    pid_t pid=fork();
    if(pid==0){
        if(panel_open())_exit(1);
        for(int y=0;y<1680;y++)memset(map+y*stride,0,1264);
        const char *lines[]={title,one,two,three};
        const int rows[]={688,810,878,1020};
        for(int i=0;i<4;i++){
            int size=i?1:3;
            while(size && width(size,lines[i])>1160)size--;
            text((1264-width(size,lines[i]))/2,rows[i],size,1,lines[i]);
        }
        struct update req={0,0,1264,1680,2,1,106,0,0};
        unsigned complete[2]={106,0};
        if(ioctl(fb,1076119086UL,&req)<0||ioctl(fb,3221767727UL,complete)<0)_exit(1);
        _exit(0);
    }
    if(pid<0)return -1;
    for(int i=0;i<160;i++){
        int status;
        pid_t ended=waitpid(pid,&status,WNOHANG);
        if(ended==pid)return status==0?0:-1;
        if(ended<0&&errno!=EINTR)return -1;
        usleep(50000);
    }
    kill(pid,SIGKILL);
    waitpid(pid,NULL,0);
    return -1;
}
/* Only a fresh key press and release on a real page-key device authorizes
 * another export. There is no implicit share when power is connected. */
static int retry_requested(unsigned timeout){
    int fd=-1;
    DIR *dir=opendir("/dev/input");
    if(!dir)return 0;
    struct dirent *entry;
    while((entry=readdir(dir))){
        if(strncmp(entry->d_name,"event",5))continue;
        int f=openat(dirfd(dir),entry->d_name,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
        if(f<0)continue;
        unsigned char keys[(KEY_MAX+8)/8]={0};
        if(ioctl(f,EVIOCGBIT(EV_KEY,sizeof(keys)),keys)>0 && (keys[193/8]&6)==6){
            fd=f;
            break;
        }
        close(f);
    }
    closedir(dir);
    if(fd<0)return 0;
    struct pollfd p={fd,POLLIN,0};
    int pressed=0,yes=0;
    puts("VC USB retry offered");
    unsigned start=(unsigned)ms();
    while((unsigned)ms()-start<timeout){
        int n=poll(&p,1,500);
        if(n<0&&errno==EINTR)continue;
        if(n<0||p.revents&(POLLERR|POLLNVAL|POLLHUP))break;
        if(!n)continue;
        struct input_event ev;
        if(read(fd,&ev,sizeof(ev))!=sizeof(ev))break;
        if(ev.type!=EV_KEY||(ev.code!=193&&ev.code!=194))continue;
        if(ev.value==1)pressed=ev.code;
        if(!ev.value&&pressed==ev.code){yes=1;break;}
    }
    close(fd);
    return yes;
}
static int usb_error(void){
    puts("VC USB storage remains closed");
    usb_message("USB interrupted","Storage could not be reopened.","Next start will open Kobo.","Check the drive on your computer.");
    return -1;
}
static int unbind_and_close(void){
    /* Disconnect the controller before releasing the file. The mass
     * storage function serializes lun/file writes with its worker. */
    if(attr(GADGET "/UDC","\n"))return -1;
    char b[64];
    int fd=open(GADGET "/UDC",O_RDONLY|O_CLOEXEC);
    if(fd<0)return -1;
    int n=read(fd,b,sizeof(b)-1);
    close(fd);
    if(n<0)return -1;
    b[n]=0;
    if(strspn(b," \r\n\t")!=(size_t)n)return -1;
    int empty=lun_empty();
    /* A delayed host close can race unbind. Never close a bound LUN. */
    for(int i=0;empty==0 && i<10;i++){
        usleep(50000);
        empty=lun_empty();
    }
    if(empty==0){
        /* Some hosts set PREVENT_ALLOW. After unbinding only, try the
         * kernel's explicit close if the ordinary close was refused. */
        if(attr(MEDIA,"\n") && lun_empty()!=1 &&
           attr(FUNC "/lun.0/forced_eject","1") && lun_empty()!=1)return -1;
    }
    if(empty<0||lun_empty()!=1)return -1;
    sync();
    if(lun_empty()!=1||!volume_free())return -1;
    puts("VC USB unbound and medium closed");
    return 0;
}
#include "usb_exchange.inc"

static int input_ready(void){
    int page=0,touch=0,power=0;
    DIR *d=opendir("/dev/input");
    if(!d)return 0;
    struct dirent *ent;
    while((ent=readdir(d))){
        if(strncmp(ent->d_name,"event",5))continue;
        int f=openat(dirfd(d),ent->d_name,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
        if(f<0)continue;
        unsigned char keys[(KEY_MAX+8)/8]={0},axes[(ABS_MAX+8)/8]={0};
#define HAS(a,b) (a[b/8] & (1u<<(b%8)))
        if(ioctl(f,EVIOCGBIT(EV_KEY,sizeof(keys)),keys)>0){
            if(HAS(keys,193)&&HAS(keys,194))page=1;
            if(HAS(keys,KEY_POWER))power=1;
        }
        if(ioctl(f,EVIOCGBIT(EV_ABS,sizeof(axes)),axes)>0 &&
           HAS(axes,ABS_MT_POSITION_X)&&HAS(axes,ABS_MT_POSITION_Y))touch=1;
#undef HAS
        close(f);
    }
    closedir(d);
    return page && touch && power;
}
static int panel_nodes(void){
    const char *nodes[]={"/dev/regal_wb","/dev/regal_tmp","/dev/regal_img","/dev/regal_cinfo",
                         "/dev/regal_waveform","/dev/fb0",NULL};
    struct stat s;
    for(int i=0;nodes[i];i++)if(stat(nodes[i],&s)||!S_ISCHR(s.st_mode))return 0;
    return !stat(WAVE "/wf_lut.gz",&s)&&S_ISREG(s.st_mode)&&s.st_size>0;
}
static int display_ready(void){
    for(int i=0;i<100 && !panel_nodes();i++)usleep(50000);
    if(!panel_nodes())return -1;
    display=fork();
    if(!display){
        int f=open("/run/display.log",O_WRONLY|O_CREAT|O_TRUNC,0600);
        if(f>=0){dup2(f,1);dup2(f,2);close(f);}
        execl("/usr/bin/mdpd","mdpd","-f",NULL);_exit(77);
    }
    if(display<0)return -1;
    char maps[64];
    snprintf(maps,sizeof(maps),"/proc/%d/maps",display);
    long started=ms();
    while(ms()-started < 8000){
        int status;
        if(waitpid(display,&status,WNOHANG)!=0){display=0;return -1;}
        FILE *f=fopen(maps,"r");
        int loaded=0;
        char line[256];
        if(f){
            while(fgets(line,sizeof(line),f))if(strstr(line,"/libmdpd.so"))loaded=1;
            fclose(f);
        }
        if(loaded && input_ready()){
            puts("VC INPUT page=1 touch=1 power=1");
            if(status_screen() || waitpid(display,NULL,WNOHANG)!=0)return -1;
            printf("VC DISPLAY ready refresh=complete elapsed_ms=%ld\n",ms()-started);
            return 0;
        }
        usleep(50000);
    }
    return -1;
}
static enum action run_app(const char *profile){
    int seal=open(SEAL,O_CREAT|O_TRUNC|O_WRONLY|O_CLOEXEC,0600);
    if(seal<0)return FAILED;
    int saved=write(seal,profile,strlen(profile))==(ssize_t)strlen(profile) && !fsync(seal);
    close(seal);
    if(!saved)return FAILED;

    int channel[2];
    if(pipe2(channel,O_NONBLOCK))return FAILED;
    printf("VC START profile=%s\n",profile);
    pid_t app=fork();
    if(!app){
        setpgid(0,0);
        close(channel[0]);
        char notify[32];
        snprintf(notify,sizeof(notify),"%d",channel[1]);
        setenv("VC_NOTIFY",notify,1);
        int null=open("/dev/null",O_RDONLY);dup2(null,0);
        execl("/bin/sh","sh","/etc/start.sh",profile,NULL);
        _exit(127);
    }
    close(channel[1]);
    if(app<0){close(channel[0]);return FAILED;}
    setpgid(app,app);
    explicit_stop=0;
    int ready=0,intent=0,bad=0,status=0;
    long limit=ms()+90000;
    enum action next=FAILED;
    for(;;){
        pid_t ended=waitpid(-1,&status,WNOHANG);
        if(ended==display){
            display=0;next=DISPLAY_LOST;break;
        }
        char byte;
        while(read(channel[0],&byte,1)==1){
            if(byte=='R'&&!ready&&!intent){
#ifdef VC_MEASURED_LAYOUT
                if(!root_readonly("ready"))shutdown_guest(0);
#endif
                if(unlink(SEAL)){bad=1;break;}
                sync();ready=1;
                printf("VC LIVE profile=%s t=%ld\n",profile,ms());
            }else if(ready&&!intent&&(byte=='P'||byte=='B')){
                intent=byte;limit=ms()+15000;
            }else{bad=1;break;}
        }
        if(ended==app){
            printf("VC END status=%d ready=%d\n",status,ready);
            if(!bad&&WIFEXITED(status)){
                next=route(ready,WEXITSTATUS(status),intent);
                explicit_stop=(next==STOP&&ready&&intent=='P'&&WEXITSTATUS(status)==88);
            }
            break;
        }
        if(bad || ended<0 || ((!ready||intent)&&ms()>limit))break;
        usleep(80000);
    }
    close(channel[0]);
    kill(-app,SIGKILL);
    waitpid(app,NULL,0);
    printf("VC ROUTE %s\n",((const char *[]){"failure","off","reboot","restart","usb","display-lost"})[next]);
    return next;
}

int main(int argc,char **argv){
    initial_ids(argc,argv);
    if(getpid()!=1)return 1;
    mount("devtmpfs","/dev","devtmpfs",0,NULL);
    int con=open("/dev/console",O_RDWR|O_NONBLOCK|O_NOCTTY|O_CLOEXEC);
    if(con>=0)for(int n=0;n<3;n++)dup2(con,n);
    setbuf(stdout,NULL);umask(0077);
    char id[32]="unknown";
    readfile("/etc/build-id",id,sizeof(id));
    startup_id(id);
    if(mount("proc","/proc","proc",0,NULL)||mount("sysfs","/sys","sysfs",0,NULL)||!identity()||
       mount("tmpfs","/tmp","tmpfs",MS_NOSUID|MS_NODEV,"size=160M,mode=1777")||
       mount("tmpfs","/run","tmpfs",MS_NOSUID|MS_NODEV,"size=2M")||
       verify(0)||verify(1)||!contains("/etc/target","tolino-vision-color"))shutdown_guest(0);
#ifdef VC_MEASURED_LAYOUT
    if(!measured_layout() || !root_readonly("init")){
        puts("R74 BLOCK layout or root mismatch");
        shutdown_guest(0);
    }
#endif
    puts("VC85 ROOT VERIFIED");
    if(mount("/dev/mmcblk0p8",WAVE,"ext4",MS_RDONLY|MS_NOSUID|MS_NODEV|MS_NOEXEC,"noload"))shutdown_guest(0);
    waveform=1;
    if(display_ready()){
        puts("VC BLOCK display or input unavailable");
        shutdown_guest(0);
    }
    if(open_books()){
        /* The original stock link is already back. An optional maintenance
         * share here can never grant another startup attempt on failure. */
        if(!usb_check_declined || !volume_free() ||
           usb_message("Storage check failed","Connect to your computer.",
               "Press a page key to share for a drive check.",
               "No key in 30 seconds: Kobo starts next time.") ||
           !retry_requested(30000U)){
            if(usb_check_declined)usb_error();
            shutdown_guest(0);
        }
        if(exchange(1,0)!=USB_OK)shutdown_guest(0);
    }
    if(mkdir(DATA "/.vc85",0700)&&errno!=EEXIST)shutdown_guest(0);

    int plain=!access(SEAL,F_OK);
    for(;;){
        enum action act=run_app(plain?"plain":"zen");
#ifdef VC_MEASURED_LAYOUT
        if(!root_readonly("exit"))shutdown_guest(0);
#endif
        if(act==FAILED && !plain){plain=1;continue;}
        if(act==RELAUNCH)continue;

        if(close_books()){
            shutdown_guest(0);
        }
        if(act==EXPORT&&display>0){
            int outcome=exchange(0,!plain);
            if(outcome==USB_OK)continue;
            if(outcome==USB_NEXT && !plain && display>0 && !mounted &&
               lun_empty()==1 && volume_free() && root_readonly("usb-exit")){
                arm_on_exit=1;
                shutdown_guest(0);
            }
            puts("VC USB stopped");
        }
        arm_on_exit=explicit_stop && !plain && act==STOP && display>0;
        shutdown_guest(0);
    }
}
