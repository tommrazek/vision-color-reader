/* The guest panel starts in Y8. Only the child changes mode and maps the framebuffer.
 * KOReader restores its preferred depth when it starts or resumes. */
static int status_screen(void){
    pid_t probe=fork();
    if(probe==0){
        if(panel_open())_exit(1);
        FILE *face=fopen("/etc/awake.y8","rb");
        if(!face)_exit(1);
        for(int y=0;y<1680;y++)if(fread(map+y*stride,1,1264,face)!=1264)_exit(1);
        fclose(face);
        struct update req={0,0,1264,1680,2,1,1,0,0};
        unsigned complete[2]={1,0};
        if(ioctl(fb,1076119086UL,&req)<0||ioctl(fb,3221767727UL,complete)<0)_exit(1);
        _exit(0);
    }
    if(probe<0)return -1;
    long limit=ms()+8000;
    while(ms()<limit){
        int status;
        pid_t ended=waitpid(probe,&status,WNOHANG);
        if(ended<0)return -1;
        if(ended==probe)return status==0?0:-1;
        usleep(50000);
    }
    kill(probe,SIGKILL);
    return -1;
}
