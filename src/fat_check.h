#ifndef VC_FAT_CHECK_H
#define VC_FAT_CHECK_H
#include <string.h>

/* dosfstools 4.2 reports a stale FAT32 FSInfo hint with the same exit
 * code as a damaged FAT. Only recognize its entire C-locale report. */
static int fat_literal(const char **p, const char *literal){
    size_t n=strlen(literal);
    if(strncmp(*p,literal,n))return 0;
    *p+=n;
    return 1;
}

static int fat_number(const char **p, unsigned *out){
    const char *start=*p;
    unsigned value=0;
    /* Nine digits cover FAT32 and fit unsigned int on the target. */
    while(**p>='0' && **p<='9'){
        if(*p-start==9)return 0;
        value=value*10+(unsigned)(**p-'0');
        (*p)++;
    }
    if(start==*p || (*start=='0' && *p-start>1))return 0;
    *out=value;
    return 1;
}

static int stale_free_count(int code, const char *report, size_t length){
    char text[256];
    if(code!=1 || length>=sizeof(text))return 0;
    memcpy(text,report,length);
    text[length]=0;
    const char *p=text;
    unsigned cached,actual,files,used,total;
    return fat_literal(&p,"fsck.fat 4.2 (2021-01-31)\nFree cluster summary wrong (") &&
           fat_number(&p,&cached) && fat_literal(&p," vs. really ") &&
           fat_number(&p,&actual) &&
           fat_literal(&p,")\n  Auto-correcting.\n\nLeaving filesystem unchanged.\n/dev/mmcblk0p12: ") &&
           fat_number(&p,&files) && fat_literal(&p," files, ") &&
           fat_number(&p,&used) && fat_literal(&p,"/") &&
           fat_number(&p,&total) && fat_literal(&p," clusters\n") &&
           p==text+length && total>=65525 && total<=0x0ffffff5U &&
           cached<=total && actual<=total && actual!=cached && used==total-actual;
}
#endif
