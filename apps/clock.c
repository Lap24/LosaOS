/* Losa OS - Clock: analog clock, stopwatch and countdown timer */
#include "ui.h"
typedef struct { int tab; bool sw_run; uint64_t sw_start, sw_el; int tm_min; bool tm_run; uint64_t tm_end; bool tm_done; } Ck;
static const char *tabs[3]={ "Clock","Stopwatch","Timer" };
static void hand(int cx,int cy,int deg,int len,int th,Color c){ gfx_line(cx,cy,cx+isin(deg)*len/1000,cy-icos(deg)*len/1000,th,c); }
static void c_draw(Window *w,int cx,int cy,int cw,int ch){
    Ck *k=w->data; (void)ch; int mx=mouse_x(),my=mouse_y(); char b[48];
    gfx_rect(cx,cy,cw,44,theme.bar);
    for(int i=0;i<3;i++){ int x=cx+14+i*112; if(i==k->tab){ gfx_rrect(x,cy+8,104,30,8,theme.accent); gfx_text_center(x,cy+14,104,tabs[i],RGB(255,255,255)); } else gfx_text_center(x,cy+14,104,tabs[i],theme.win_text); }
    if(k->tab==0){
        DateTime d; rtc_read(&d); int ox=cx+cw/2, oy=cy+190, R=130;
        gfx_circle(ox,oy,R+6,theme.border); gfx_circle(ox,oy,R+4,theme.field);
        for(int i=0;i<60;i++){ int len=(i%5==0)?14:6; int x0=ox+isin(i*6)*(R-len)/1000, y0=oy-icos(i*6)*(R-len)/1000, x1=ox+isin(i*6)*(R-2)/1000, y1=oy-icos(i*6)*(R-2)/1000;
            gfx_line(x0,y0,x1,y1,(i%5==0)?3:1,(i%5==0)?theme.win_text:theme.muted); }
        hand(ox,oy,(d.hour%12)*30+d.min/2,R*5/10,6,theme.win_text); hand(ox,oy,d.min*6+d.sec/10,R*75/100,4,theme.win_text); hand(ox,oy,d.sec*6,R*85/100,2,RGB(230,70,70));
        gfx_circle(ox,oy,7,theme.accent);
        ksnprintf(b,sizeof b,"%02d:%02d:%02d",d.hour,d.min,d.sec); gfx_text_center(cx,cy+350,cw,b,theme.win_text);
        ksnprintf(b,sizeof b,"%04d-%02d-%02d",d.year,d.month,d.day); gfx_text_center(cx,cy+376,cw,b,theme.muted);
    } else if(k->tab==1){
        uint64_t e=k->sw_run?k->sw_el+(timer_ticks()-k->sw_start):k->sw_el;
        ksnprintf(b,sizeof b,"%02lu:%02lu.%02lu",(unsigned long)(e/6000),(unsigned long)((e/100)%60),(unsigned long)(e%100));
        gfx_text_huge((cw-gfx_text_huge_w(b))/2+cx,cy+110,b,theme.win_text);
        ui_button(cx+cw/2-130,cy+260,120,40,k->sw_run?"Stop":"Start",mx,my); ui_button(cx+cw/2+10,cy+260,120,40,"Reset",mx,my);
    } else {
        int rem=0; if(k->tm_run){ uint64_t now=timer_ticks(); rem=k->tm_end>now?(int)((k->tm_end-now)/100):0; } else rem=k->tm_min*60;
        ksnprintf(b,sizeof b,"%02d:%02d",rem/60,rem%60); gfx_text_huge((cw-gfx_text_huge_w(b))/2+cx,cy+90,b,k->tm_done?RGB(230,70,70):theme.win_text);
        ui_button(cx+cw/2-130,cy+210,60,36,"-",mx,my); ui_button(cx+cw/2-60,cy+210,120,36,"minutes",mx,my); ui_button(cx+cw/2+70,cy+210,60,36,"+",mx,my);
        ui_button(cx+cw/2-130,cy+280,120,40,k->tm_run?"Cancel":"Start",mx,my);
        if(k->tm_done) gfx_text_center(cx,cy+340,cw,"Time is up!",RGB(230,70,70));
    }
}
static void c_mouse(Window *w,int lx,int ly,int b,int ev){
    Ck *k=w->data; (void)b; if(ev!=MOUSE_DOWN) return; int cw=w->w-2;
    if(ly<44){ for(int i=0;i<3;i++) if(in_rect(lx,ly,14+i*112,8,104,30)) k->tab=i; return; }
    if(k->tab==1){
        if(in_rect(lx,ly,cw/2-130,260,120,40)){ if(k->sw_run){ k->sw_el+=timer_ticks()-k->sw_start; k->sw_run=false; } else { k->sw_start=timer_ticks(); k->sw_run=true; } }
        if(in_rect(lx,ly,cw/2+10,260,120,40)){ k->sw_run=false; k->sw_el=0; }
    } else if(k->tab==2){
        if(in_rect(lx,ly,cw/2-130,210,60,36)&&k->tm_min>1&&!k->tm_run) k->tm_min--;
        if(in_rect(lx,ly,cw/2+70,210,60,36)&&k->tm_min<180&&!k->tm_run) k->tm_min++;
        if(in_rect(lx,ly,cw/2-130,280,120,40)){ if(k->tm_run) k->tm_run=false; else { k->tm_end=timer_ticks()+(uint64_t)k->tm_min*6000; k->tm_run=true; k->tm_done=false; } }
    }
}
static void c_tick(Window *w){ Ck *k=w->data; if(k->tab==0||k->sw_run||k->tm_run) wm_dirty();
    if(k->tm_run&&timer_ticks()>=k->tm_end){ k->tm_run=false; k->tm_done=true; wm_toast("Timer finished!"); } }
static void c_close(Window *w){ kfree(w->data); }
Window *app_clock(void){
    Window *w=wm_create_i("clock","Clock",420,440); if(!w) return 0;
    Ck *k=kzalloc(sizeof *k); k->tm_min=5; w->data=k; w->fixed=true; w->draw=c_draw; w->on_mouse=c_mouse; w->on_tick=c_tick; w->on_close=c_close; return w;
}
