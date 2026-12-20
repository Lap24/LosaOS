/* Linear framebuffer output (mode set by the bootloader) */
#include "drivers.h"
void video_init(void){ kprintf("video: %ux%u pitch %u bpp %u (r<<%u g<<%u b<<%u)\n",g_boot.fb_w,g_boot.fb_h,g_boot.fb_pitch,g_boot.fb_bpp,g_boot.rshift,g_boot.gshift,g_boot.bshift); }
void video_present(const uint32_t *bb){
    uint32_t w=g_boot.fb_w,h=g_boot.fb_h;
    bool std = g_boot.rshift==16 && g_boot.gshift==8 && g_boot.bshift==0;
    for(uint32_t y=0;y<h;y++){
        uint32_t *dst=(uint32_t*)((uint8_t*)g_boot.fb+(uint64_t)y*g_boot.fb_pitch);
        const uint32_t *src=bb+(uint64_t)y*w;
        if(std) memcpy(dst,src,(size_t)w*4);
        else for(uint32_t x=0;x<w;x++){ uint32_t c=src[x]; dst[x]=((c>>16&255)<<g_boot.rshift)|((c>>8&255)<<g_boot.gshift)|((c&255)<<g_boot.bshift); }
    }
}
