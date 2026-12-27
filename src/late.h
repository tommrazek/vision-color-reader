/* Run only after all app children have exited, the data
 * volume has been unmounted, and normal shutdown was explicitly requested.
 * The persistent root stays absent from the reader's working namespace. */
#define LATE "/mnt"
#define LOCKED (MS_NOSUID|MS_NODEV|MS_NOEXEC)
static int late_root(int ro) {
    struct stat p,s,d;
    struct statfs fs;
    struct statvfs v;
    return !stat("/dev/mmcblk0p10",&p)&&S_ISBLK(p.st_mode)&&
       !stat(LATE,&s)&&s.st_dev==p.st_rdev&&!statfs(LATE,&fs)&&fs.f_type==0xef53&&
       !statvfs(LATE,&v)&&v.f_frsize==4096&&!!(v.f_flag&ST_RDONLY)==ro&&
       v.f_bavail>MINIMUM/4096&&v.f_favail>=6&&
       !lstat(LATE "/sbin",&d)&&S_ISDIR(d.st_mode)&&d.st_dev==s.st_dev&&!d.st_uid&&!(d.st_mode&0022);
}
static int late_file(const char *file, unsigned long len,const unsigned char *sum,mode_t mode) {
    int fd=open(file,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return 0;
    struct stat s,p;
    int ok=!fstat(fd,&s)&&!stat(LATE,&p)&&s.st_dev==p.st_dev&&S_ISREG(s.st_mode)&&
      !s.st_uid&&!s.st_gid&&s.st_nlink==1&&(s.st_mode&07777)==mode&&s.st_size==len&&bytes_ok(fd,len,sum);
    return !close(fd)&&ok;
}
static int missing(const char *file) {
    struct stat s;
    return lstat(file,&s)<0&&errno==ENOENT;
}
static int stock_path(void) {
    return link_is(LATE ACTIVE,ORIGINAL)&&missing(LATE RETURN)&&missing(LATE INVOKE)&&
        missing(LATE PENDING)&&missing(LATE "/sbin/.vc85-file");
}
static int late_arm(const unsigned char *selector_sum, unsigned long selector_bytes,mode_t init_mode) {
    if(getpid()!=1||!profile()||!part_layout()||
       mount("/dev/mmcblk0p10",LATE,"ext4",LOCKED|MS_RDONLY,"noload"))return 0;
    int healthy=late_root(1)&&stock_path()&&
        late_file(LATE ORIGINAL,STOCK_LEN,stock_sum,init_mode)&&
        late_file(LATE LAUNCH,selector_bytes,selector_sum,0500)&&
        late_file(LATE IMAGE,LOGICAL,image_sum,0400);
    int ok=0;
    if(healthy&&!mount(NULL,LATE,NULL,LOCKED|MS_REMOUNT,NULL)){
        ok=late_root(0)&&stock_path()&&
            !symlink(ORIGINAL,LATE RETURN)&&!symlink(LAUNCH,LATE INVOKE)&&
            flushdir(LATE "/sbin")&&link_is(LATE ACTIVE,ORIGINAL)&&
            link_is(LATE RETURN,ORIGINAL)&&link_is(LATE INVOKE,LAUNCH)&&
            !rename(LATE INVOKE,LATE ACTIVE)&&flushdir(LATE "/sbin")&&
            link_is(LATE ACTIVE,LAUNCH)&&link_is(LATE RETURN,ORIGINAL);
        sync();
        if(mount(NULL,LATE,NULL,LOCKED|MS_REMOUNT|MS_RDONLY,NULL)||!late_root(1))ok=0;
    }
    if(umount(LATE))ok=0;
    return ok;
}
