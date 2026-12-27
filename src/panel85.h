/* Linux fbdev + the 36-byte Kobo MTK HWTCON update ABI used in KOReader. */
struct update { uint32_t top,left,width,height,waveform,full,id,flags,dither; };
_Static_assert(sizeof(struct update)==36,"HWTCON request size");
static int fb=-1;
static unsigned char *map;
static unsigned stride, marker;
static struct glyph { int w,h,l,t,advance; unsigned char *alpha; } glyphs[4][95];

static int panel_open(void) {
    // MTK chooses depth from the MDP input, as FBInk documents.
    int c=open("/sys/devices/platform/14000000.hwtcon/mdp_src_format",O_WRONLY);
    if(c<0){perror("VC MDP format node");return -1;}
    int written=write(c,"Y8",3);
    printf("VC MDP Y8 write=%d\n",written);
    if(written<0)return -1;
    close(c);
    struct fb_var_screeninfo v={0};
    struct fb_fix_screeninfo x={0};
    fb=open("/dev/fb0",O_RDWR|O_CLOEXEC);
    if(fb<0 || ioctl(fb,FBIOGET_VSCREENINFO,&v))return -1;
    v.rotate=1; v.bits_per_pixel=8; v.grayscale=1; v.activate=FB_ACTIVATE_NOW|FB_ACTIVATE_FORCE;
    if(ioctl(fb,FBIOPUT_VSCREENINFO,&v))return -1;
    if(ioctl(fb,FBIOGET_VSCREENINFO,&v)||ioctl(fb,FBIOGET_FSCREENINFO,&x))return -1;
    printf("VC FB %ux%u bpp=%u stride=%u rotate=%u driver=%.16s\n",v.xres,v.yres,v.bits_per_pixel,x.line_length,v.rotate,x.id);
    if(v.xres!=1264||v.yres!=1680||v.bits_per_pixel!=8||x.line_length<1264||
       x.smem_len/1680<x.line_length){errno=EINVAL;return -1;}
    stride=x.line_length;
    map=mmap(NULL,x.smem_len,PROT_READ|PROT_WRITE,MAP_SHARED,fb,0);
    if(map==MAP_FAILED)return -1;
    FILE *f=fopen("/etc/glyphs","rb");
    if(!f)return -1;
    for(int i=0;i<4;i++)for(int j=0;j<95;j++){
        struct glyph *g=&glyphs[i][j];
        g->w=getc(f);g->h=getc(f);g->l=(signed char)getc(f);
        g->t=(signed char)getc(f);g->advance=getc(f);
        if(g->w<0||g->h<0||g->advance<0)return -1;
        size_t n=g->w*g->h;
        g->alpha=malloc(n+1);
        if(!g->alpha || fread(g->alpha,1,n,f)!=n)return -1;
    }
    fclose(f);
    return 0;
}
