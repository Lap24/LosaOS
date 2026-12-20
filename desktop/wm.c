/* Losa OS - window manager: rounded windows, soft shadows, traffic-light buttons */
#include "desktop.h"

#define MAXWIN 24
int wm_work_y, wm_work_h;
static Window *wins[MAXWIN]; static int nwin;
static bool dirty_flag=true;
static Window *drag_win, *capture; static int drag_dx, drag_dy;

void wm_dirty(void){ dirty_flag=true; }
bool wm_take_dirty(void){ bool d=dirty_flag; dirty_flag=false; return d; }
int wm_count(void){ return nwin; }
Window *wm_at(int i){ return wins[i]; }

Window *wm_create_i(const char *icon,const char *title,int w,int h){
    if(nwin>=MAXWIN) return 0;
    if(!wm_work_h){ wm_work_y=0; wm_work_h=gfx_h; }
    Window *win=kzalloc(sizeof *win); if(!win) return 0;
    strlcpy_(win->title,title,sizeof win->title); strlcpy_(win->icon,icon,sizeof win->icon);
    if(w>gfx_w) w=gfx_w; if(h>wm_work_h) h=wm_work_h;
    int off=(nwin%8)*30; win->w=w; win->h=h;
    win->x=110+off; win->y=wm_work_y+30+off;
    if(win->x+w>gfx_w) win->x=gfx_w-w; if(win->y+h>wm_work_y+wm_work_h) win->y=wm_work_y+wm_work_h-h;
    if(win->x<0) win->x=0; if(win->y<wm_work_y) win->y=wm_work_y;
    win->alive=true; wins[nwin++]=win; wm_dirty(); return win;
}
Window *wm_create(const char *title,int w,int h){ return wm_create_i("",title,w,h); }
void wm_close(Window *w){ w->alive=false; wm_dirty(); }
void wm_reap(void){
    for(int i=0;i<nwin;){
        Window *w=wins[i];
        if(w->alive){ i++; continue; }
        if(w->on_close) w->on_close(w);
        if(drag_win==w) drag_win=0; if(capture==w) capture=0;
        for(int k=i;k<nwin-1;k++) wins[k]=wins[k+1];
        nwin--; kfree(w); wm_dirty();
    }
}
void wm_focus(Window *w){
    int i=0; while(i<nwin&&wins[i]!=w) i++; if(i==nwin) return;
    for(;i<nwin-1;i++) wins[i]=wins[i+1];
    wins[nwin-1]=w; w->minimized=false; wm_dirty();
}
Window *wm_focused(void){ for(int i=nwin-1;i>=0;i--) if(!wins[i]->minimized) return wins[i]; return 0; }

static void maximize_toggle(Window *w){
    if(w->fixed) return;
    if(!w->maximized){ w->rx=w->x; w->ry=w->y; w->rw=w->w; w->rh=w->h; w->x=0; w->y=wm_work_y; w->w=gfx_w; w->h=wm_work_h; w->maximized=true; }
    else { w->x=w->rx; w->y=w->ry; w->w=w->rw; w->h=w->rh; w->maximized=false; }
    wm_dirty();
}
/* title-bar button centres */
static int bx_close(Window *w){ return w->x+w->w-18; }
static int bx_max(Window *w){ return w->x+w->w-40; }
static int bx_min(Window *w){ return w->x+w->w-62; }
static bool near(int x,int y,int cx,int cy){ return x>=cx-9&&x<=cx+9&&y>=cy-9&&y<=cy+9; }

void wm_draw_all(void){
    Window *top=wm_focused();
    for(int i=0;i<nwin;i++){
        Window *w=wins[i]; if(w->minimized) continue;
        bool foc=(w==top), mx=w->maximized; int r=mx?0:9;
        if(!mx) gfx_shadow(w->x,w->y,w->w,w->h);
        gfx_rrect(w->x,w->y,w->w,w->h,r,foc?theme.accent_dark:theme.border);
        Color c1=foc?theme.accent:gfx_blend(theme.bar,theme.border,60), c2=foc?theme.accent_dark:gfx_blend(theme.bar,theme.border,110);
        for(int j=0;j<TITLE_H;j++){
            gfx_rect(w->x+1+(j<r?(r-1-j)/2:0),w->y+j+1,w->w-2-(j<r?(r-1-j):0),1,gfx_blend(c1,c2,j*256/TITLE_H));
        }
        gfx_icon(w->icon[0]?w->icon:"app:?",w->x+9,w->y+6,18);
        gfx_clip(w->x+32,w->y,w->w-110,TITLE_H); gfx_text(w->x+32,w->y+6,w->title,RGB(255,255,255)); gfx_noclip();
        int cy=w->y+TITLE_H/2+1;
        gfx_circle(bx_close(w),cy,7,RGB(236,92,92));
        if(!w->fixed){ gfx_circle(bx_max(w),cy,7,RGB(92,200,112)); gfx_circle(bx_min(w),cy,7,RGB(244,192,72)); }
        int px=w->x+1, py=w->y+TITLE_H+1, pw=w->w-2, ph=w->h-TITLE_H-2;
        gfx_rrect_ex(px,py,pw,ph,0,mx?0:r-1,theme.win_bg);
        if(w->draw){ gfx_clip(px,py,pw,ph); w->draw(w,px,py,pw,ph); gfx_noclip(); }
    }
}

static Window *hit(int x,int y){
    for(int i=nwin-1;i>=0;i--){ Window *w=wins[i]; if(!w->minimized && in_rect(x,y,w->x,w->y,w->w,w->h)) return w; }
    return 0;
}
bool wm_mouse(int x,int y,int buttons,int ev){
    if(drag_win){
        if(ev==MOUSE_UP) drag_win=0;
        else { drag_win->x=x-drag_dx; drag_win->y=y-drag_dy;
            if(drag_win->y<wm_work_y) drag_win->y=wm_work_y; if(drag_win->y>wm_work_y+wm_work_h-TITLE_H) drag_win->y=wm_work_y+wm_work_h-TITLE_H; wm_dirty(); }
        return true;
    }
    if(capture){
        Window *w=capture; if(ev==MOUSE_UP) capture=0;
        if(w->on_mouse) w->on_mouse(w,x-(w->x+1),y-(w->y+TITLE_H+1),buttons,ev);
        wm_dirty(); return true;
    }
    if(ev!=MOUSE_DOWN) return hit(x,y)!=0;
    Window *w=hit(x,y); if(!w) return false;
    if(w!=wm_focused()) wm_focus(w);
    if(y<w->y+TITLE_H+1){
        int cy=w->y+TITLE_H/2+1;
        if(near(x,y,bx_close(w),cy)){ wm_close(w); return true; }
        if(!w->fixed && near(x,y,bx_max(w),cy)){ maximize_toggle(w); return true; }
        if(!w->fixed && near(x,y,bx_min(w),cy)){ w->minimized=true; wm_dirty(); return true; }
        if(!w->maximized){ drag_win=w; drag_dx=x-w->x; drag_dy=y-w->y; }
        return true;
    }
    capture=w;
    if(w->on_mouse) w->on_mouse(w,x-(w->x+1),y-(w->y+TITLE_H+1),buttons,ev);
    wm_dirty(); return true;
}
void wm_key(int key,int mods){ Window *w=wm_focused(); if(w&&w->on_key){ w->on_key(w,key,mods); wm_dirty(); } }
void wm_tick(void){ for(int i=0;i<nwin;i++) if(wins[i]->on_tick && !wins[i]->minimized) wins[i]->on_tick(wins[i]); }

/* ---- message box ---- */
typedef struct { char text[256]; } MsgData;
static void msg_draw(Window *w,int cx,int cy,int cw,int ch){
    MsgData *m=w->data; int y=cy+16; char line[64]; const char *p=m->text;
    while(*p&&y<cy+ch-50){
        int n=0; while(*p&&*p!='\n'&&n<(cw-32)/CW&&n<63) line[n++]=*p++;
        line[n]=0; if(*p=='\n') p++; gfx_text(cx+16,y,line,theme.win_text); y+=CH;
    }
    ui_button(cx+cw/2-40,cy+ch-42,80,30,"OK",mouse_x(),mouse_y());
}
static void msg_mouse(Window *w,int lx,int ly,int b,int ev){
    (void)b; if(ev==MOUSE_DOWN && in_rect(lx,ly,(w->w-2)/2-40,w->h-TITLE_H-2-42,80,30)) wm_close(w);
}
static void msg_key(Window *w,int k,int m){ (void)m; if(k=='\n'||k==27) wm_close(w); }
static void msg_close(Window *w){ kfree(w->data); }
void wm_msgbox(const char *title,const char *text){
    Window *w=wm_create_i("about",title,380,180); if(!w) return;
    MsgData *m=kzalloc(sizeof *m); strlcpy_(m->text,text,sizeof m->text);
    w->data=m; w->fixed=true; w->draw=msg_draw; w->on_mouse=msg_mouse; w->on_key=msg_key; w->on_close=msg_close;
    wm_focus(w);
}
