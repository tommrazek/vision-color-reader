/* Never remount an unexpected root. */
#include <sys/statvfs.h>
struct measured_part { const char *label,*start,*sectors; };
static const struct measured_part target[]={
#include "measured_parts.inc"
};

static int root_readonly(const char *stage){
    struct stat root,block;
    struct statvfs flags;
    if(stat("/",&root) || stat("/dev/mmcblk0p10",&block) || !S_ISBLK(block.st_mode)
       || root.st_dev!=block.st_rdev || statvfs("/",&flags) || !(flags.f_flag&ST_RDONLY)
       || !contains("/proc/mounts"," / ext4 ro,")){
        printf("R74 BLOCK root stage=%s\n",stage);
        return 0;
    }
    printf("R74 ROOT stage=%s system_a=p10 ext4=ro\n",stage);
    return 1;
}
static int match_field(char *data,const char *field){
    char *line;
    while((line=strsep(&data,"\n"))!=NULL)if(!strcmp(line,field))return 1;
    return 0;
}
static int measured_layout(void){
    const size_t count=sizeof(target)/sizeof(*target);
    DIR *d=opendir("/sys/class/block");
    if(!d)return 0;
    size_t seen=0;
    struct dirent *entry;
    while((entry=readdir(d)))if(!strncmp(entry->d_name,"mmcblk0p",8))seen++;
    closedir(d);
    if(seen!=count){printf("R74 count=%zu expected=%zu\n",seen,count);return 0;}
    for(size_t i=0;i<count;i++){
        const char *field[]={"start","size","uevent"};
        const char *expected[]={target[i].start,target[i].sectors,target[i].label};
        for(int j=0;j<3;j++){
            char path[96],value[1024];
            snprintf(path,sizeof(path),"/sys/class/block/mmcblk0p%zu/%s",i+1,field[j]);
            if(readfile(path,value,sizeof(value))<1 || (j<2 ? strcmp(value,expected[j])!=0 :
               !match_field(value,expected[j]))){
                printf("R74 mismatch p%zu %s\n",i+1,field[j]);return 0;
            }
        }
    }
    puts("R74 GPT all 13 labels, starts and lengths match");
    return 1;
}
