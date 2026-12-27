enum usb_outcome { USB_OK=0, USB_NEXT=1 };
/* This is a request to the shutdown path, never a selection here. Limit it
 * to a completed read-only check after confirmed release of the medium. */
static int next_try(void){
    if(!usb_check_declined||lun_empty()!=1||!volume_free())return usb_error();
    puts("VC USB storage remains closed");
    puts("VC USB request one retry");
    usb_message("USB interrupted","Storage is still closed. Powering off.",
                "Start normally to try Zen once.",
                "If the check fails, you can share again.");
    return USB_NEXT;
}
static int exchange(int maintenance,int allow_retry){
    static int created;
    char name[64],statefile[128];
    if(mounted||!volume_free()||single_controller(name))return usb_error();
    snprintf(statefile,sizeof(statefile),"/sys/class/udc/%s/state",name);
    if(!created){
        if(mount("configfs","/sys/kernel/config","configfs",MS_NOSUID|MS_NODEV|MS_NOEXEC,NULL)||
           mkdir(GADGET,0700)||attr(GADGET "/idVendor","0x1d6b")||
           attr(GADGET "/idProduct","0x0104")||mkdir(FUNC,0700)||
           attr(FUNC "/lun.0/removable","1")||mkdir(GADGET "/configs/c.1",0700)||
           symlink(FUNC,GADGET "/configs/c.1/mass_storage.0"))return usb_error();
        created=1;
    }
    for(int attempt=0;attempt<3;attempt++){
        if(attempt||maintenance){
            if(usb_message("USB transfer","Reconnect to your computer.","Eject the drive, then unplug.","Zen will check storage again."))return usb_error();
        }
        if(!volume_free()||lun_empty()!=1||attr(MEDIA,userdata)||attr(GADGET "/UDC",name))return usb_error();
        printf("VC USB exported exclusive=1 controller=%s\n",name);
        unsigned begin=(unsigned)ms(),released=0;
        int ejected=0,configured=0,detached=0,waiting=0;
        for(;;){
            char state[64];
            int empty=lun_empty();
            if(empty<0||readfile(statefile,state,sizeof(state))<=0)return usb_error();
            if(!strcmp(state,"configured")&&!configured){puts("VC USB configured");configured=1;}
            if(configured&&empty&&!waiting){
                puts("VC USB medium released, waiting for disconnect");
                waiting=1;
                released=(unsigned)ms();
            }
            if(waiting==1 && empty && !strcmp(state,"configured") &&
               (unsigned)ms()-released>=2000U){
                /* SCSI release is not physical removal. Make that visible. */
                usb_message("Drive ejected","Unplug the cable to continue.",
                            "Zen will check storage.","");
                puts("VC USB unplug prompt");
                waiting=2;
            }
            if(!strcmp(state,"not attached")){
                if(!detached++)puts("VC USB controller detached");
            }else detached=0;
            unsigned age=(unsigned)ms()-begin;
            if(detached>=6 && (configured || age>=(attempt?120000U:8000U))){
                ejected=configured&&empty;
                break;
            }
            /* Never time out an enumerated host or release on a bus reset. */
            if(!configured&&age>=120000U)break;
            usleep(100000);
        }
        if(unbind_and_close())return usb_error();
        puts(ejected?"VC USB ejected and unbound":"VC USB unplugged without eject");
        if(!open_books()){
            puts("VC USB safe return");
            return 0;
        }
        /* Never expose a filesystem while the checker could still be active. */
        if(!allow_retry||!volume_free()||!usb_check_declined)return usb_error();
        if(attempt==2)return next_try();
        if(usb_message("USB interrupted",
               attempt?"Eject alone did not clear the storage check.":"The storage check did not pass.",
               "Reconnect and press a page key to share.",
               "No key in 2 minutes: one Zen start requested.") ||
           !retry_requested(120000U))return next_try();
    }
    return usb_error();
}
