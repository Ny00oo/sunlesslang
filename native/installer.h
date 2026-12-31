#pragma once
#include "install.h"

/* One-shot boot mode only. USB and SaveFS have not yet started. Borrow the
   first four USB DMA pages for the read-only mirror of the Live medium. */
static bool install_copy(Disk *src,Disk *dst,bool interrupt){
    Byte pair[2*SECTOR],block[SECTOR],check[SECTOR];
    if(!transfer(src,READ_BLOCK,0,pair) || !transfer(dst,READ_BLOCK,0,pair+SECTOR) ||
       !install_empty(pair+SECTOR) || launch_guest(false,pair)!=INSTALL_SECTORS) return false;
    for(unsigned i=1;i<INSTALL_SECTORS;i++){
        if(!transfer(dst,READ_BLOCK,i,check)) return false;
        for(unsigned j=0;j<SECTOR;j++) if(check[j]) return false;
    }
    logline("INSTALL APPROVED");
    for(unsigned i=1;i<INSTALL_SECTORS;i++){
        if(!transfer(src,READ_BLOCK,i,block)) return false;
        unsigned j=0;
        while(j<SECTOR && !block[j]) j++;
        if(j<SECTOR && !transfer(dst,WRITE_BLOCK,i,block)) return false;
        if(interrupt && i==200){
            logline("INSTALL INTERRUPTED");
            stop(9);
        }
    }
    if(!transfer(dst,SYNC_BLOCK,0,NULL)) return false;
    for(unsigned i=1;i<INSTALL_SECTORS;i++){
        if(!transfer(src,READ_BLOCK,i,block) || !transfer(dst,READ_BLOCK,i,check)) return false;
        for(unsigned j=0;j<SECTOR;j++) if(block[j]!=check[j]) return false;
    }
    /* Commit the boot signature only after durable payload verification. */
    if(!transfer(dst,READ_BLOCK,0,check) || !install_empty(check) ||
       !transfer(dst,WRITE_BLOCK,0,pair) || !transfer(dst,SYNC_BLOCK,0,NULL) ||
       !transfer(dst,READ_BLOCK,0,check)) return false;
    for(unsigned j=0;j<SECTOR;j++) if(check[j]!=pair[j]) return false;
    return true;
}

static void install_if_requested(void){
    Byte mode=0;
    unsigned size=0;
    if(!vm_external(&mode,&size,"opt/sunless/ins",1)) return;
    Disk src={0},dst={0};
    bool ok=size==1 && (mode==1 || mode==2) &&
        disk_open(&src,8<<11,DMA,INSTALL_SECTORS,true) &&
        disk_open(&dst,10<<11,DISK_BASE,INSTALL_SECTORS,false) &&
        install_copy(&src,&dst,mode==2);
    if(dst.online) disk_stop(&dst);
    if(src.online) disk_stop(&src);
    if(!ok){
        logline("INSTALL REFUSED");
        stop(9);
    }
    logline("INSTALL VERIFIED");
    /* Q35 full reset. The launcher uses -no-reboot, detaches the Live medium
       and cold boots the new disk with a fresh firmware variable store. */
    out8(0xcf9,2);
    out8(0xcf9,6);
    stop(9);
}
