/* This is part of the read-only reader PID 1. It is called only on clean
 * Zen shutdown, after app and display exit, and after closing user storage. */
#define _GNU_SOURCE
#include "paths.h"
#include <sys/wait.h>
static unsigned char image_sum[32],selector_sum[32];
#include "late.h"
static int valid;
void initial_ids(int argc,char **argv){
    if(getpid()!=1||argc!=2||strlen(argv[1])!=128)return;
    for(int i=0;i<128;i++){
        int c=argv[1][i],v;
        if(c>='0'&&c<='9')v=c-'0';
        else if(c>='a'&&c<='f')v=c-'a'+10;
        else return;
        unsigned char *p=i<64?image_sum:selector_sum;
        p[(i%64)/2]|=(unsigned char)(v<<(i%2?0:4));
    }
    valid=1;
}
int select_next(void){
    (void)factory;
    (void)root_ok;
    int status;
    /* A surviving child (including a reparented app process) vetoes re-arm. */
    while(waitpid(-1,&status,WNOHANG)>0){}
    if(!valid||waitpid(-1,&status,WNOHANG)!=-1||errno!=ECHILD)return 0;
    return late_arm(selector_sum,SELECTOR_BYTES,0755);
}
