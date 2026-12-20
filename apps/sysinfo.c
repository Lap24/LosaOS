/* Losa OS - About / system information */
#include "ui.h"
#include "repo.h"
static void a_draw(Window *w,int cx,int cy,int cw,int ch){
    (void)w; (void)ch; char v[13],b[49],l[160]; cpu_vendor(v); cpu_brand(b);
    gfx_gradient(cx,cy,cw,92,theme.accent,theme.accent_dark);
    gfx_icon("about",cx+20,cy+22,48); gfx_text_big(cx+84,cy+30,"LOSA OS",RGB(255,255,255));
    ksnprintf(l,sizeof l,"v%s \"%s\"",sys_version(),LOSA_CODENAME); gfx_text(cx+cw-gfx_text_w(l)-18,cy+38,l,RGB(255,255,255));
    int y=cy+112; uint64_t s=timer_ticks()/TIMER_HZ;
    #define LINE(k,...) do{ gfx_text(cx+24,y,k,theme.muted); ksnprintf(l,sizeof l,__VA_ARGS__); gfx_text(cx+110,y,l,theme.win_text); y+=24; }while(0)
    LINE("CPU","%s",b);
    LINE("Memory","%lu MiB usable, heap %lu / %lu KiB",(unsigned long)(g_boot.mem_usable>>20),(unsigned long)(heap_used()>>10),(unsigned long)(heap_total()>>10));
    LINE("Display","%ux%u, %u bpp",g_boot.fb_w,g_boot.fb_h,g_boot.fb_bpp);
    LINE("Devices","%d PCI, %d ATA disk(s)",pci_count(),ata_count());
    LINE("Uptime","%lu min %lu s",(unsigned long)(s/60),(unsigned long)(s%60));
    LINE("Boot","%s",g_boot.cmdline[0]?g_boot.cmdline:"(none)");
    #undef LINE
    ui_button(cx+24,cy+ch-52,150,32,"Open Settings",mouse_x(),mouse_y());
}
static void a_mouse(Window *w,int lx,int ly,int b,int ev){ (void)w;(void)b; if(ev==MOUSE_DOWN && in_rect(lx,ly,24,w->h-TITLE_H-2-52,150,32)) app_launch("settings"); }
Window *app_about(void){
    Window *w=wm_create_i("about","About Losa OS",520,380); if(!w) return 0;
    w->fixed=true; w->draw=a_draw; w->on_mouse=a_mouse; return w;
}
