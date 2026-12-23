/* Losa OS - Task Manager: running windows, memory graph, uptime */
#include "ui.h"
#include "fs.h"
#include "desktop.h"
#define HN 60
typedef struct { int hist[HN]; int n; uint64_t last; int sel; } Tm;
static void t_tick(Window *w){
    Tm *t=w->data; uint64_t now=timer_ticks(); if(now-t->last<100) return; t->last=now;
    if(t->n==HN){ memmove(t->hist,t->hist+1,(HN-1)*sizeof(int)); t->n=HN-1; }
    t->hist[t->n++]=(int)(heap_used()>>10); wm_dirty();
}
static void card(int x,int y,int w,const char *title,const char *val){
    gfx_rrect(x,y,w,64,10,theme.bar); gfx_text_small(x+14,y+10,title,theme.muted); gfx_text_head(x+14,y+28,val,theme.win_text);
}
static void t_draw(Window *w,int cx,int cy,int cw,int ch){
    Tm *t=w->data; (void)ch; char b[64]; uint64_t s=timer_ticks()/TIMER_HZ; int kw=(cw-48)/3;
    ksnprintf(b,sizeof b,"%lu / %lu MiB",(unsigned long)(heap_used()>>20),(unsigned long)(heap_total()>>20)); card(cx+16,cy+14,kw,"MEMORY IN USE",b);
    ksnprintf(b,sizeof b,"%lum %lus",(unsigned long)(s/60),(unsigned long)(s%60)); card(cx+24+kw,cy+14,kw,"UPTIME",b);
    ksnprintf(b,sizeof b,"%d win / %lu files",wm_count(),(unsigned long)fs_total_files()); card(cx+32+2*kw,cy+14,kw,"SYSTEM",b);
    /* memory graph */
    int gx=cx+16, gy=cy+92, gw=cw-32, gh=96; gfx_rrect(gx,gy,gw,gh,10,theme.bar);
    int mx=1; for(int i=0;i<t->n;i++) if(t->hist[i]>mx) mx=t->hist[i]; mx=mx*5/4+1;
    for(int i=1;i<t->n;i++){ int x0=gx+8+(i-1)*(gw-16)/(HN-1), x1=gx+8+i*(gw-16)/(HN-1);
        int y0=gy+gh-8-t->hist[i-1]*(gh-16)/mx, y1=gy+gh-8-t->hist[i]*(gh-16)/mx; gfx_line(x0,y0,x1,y1,2,theme.accent); }
    gfx_text_small(gx+10,gy+6,"Memory (last minute)",theme.muted);
    /* window list */
    gfx_text_bold(cx+16,cy+200,"Running windows",theme.win_text);
    int y=cy+224, n=wm_count();
    for(int i=0;i<n&&i<7;i++,y+=32){ Window *x=wm_at(i);
        if(i==t->sel) gfx_rrect(cx+12,y,cw-24,30,8,theme.sel);
        gfx_icon(x->icon[0]?x->icon:"app:?",cx+20,y+4,22); gfx_clip(cx+50,y,cw-190,30); gfx_text(cx+50,y+7,x->title,theme.win_text); gfx_noclip();
        gfx_text_small(cx+cw-170,y+9,x->minimized?"minimized":(x->maximized?"maximized":"running"),theme.muted);
        ui_button(cx+cw-96,y+2,80,26,"End task",mouse_x(),mouse_y());
    }
}
static void t_mouse(Window *w,int lx,int ly,int b,int ev){
    Tm *t=w->data; (void)b; if(ev!=MOUSE_DOWN) return; int cw=w->w-2;
    if(ly>=224){ int i=(ly-224)/32; if(i<wm_count()&&i<7){ t->sel=i; if(lx>=cw-96) wm_close(wm_at(i)); } }
}
static void t_close(Window *w){ kfree(w->data); }
Window *app_taskmgr(void){
    Window *w=wm_create_i("taskmgr","Task Manager",600,470); if(!w) return 0;
    w->data=kzalloc(sizeof(Tm)); w->fixed=true; w->draw=t_draw; w->on_mouse=t_mouse; w->on_tick=t_tick; w->on_close=t_close; return w;
}
