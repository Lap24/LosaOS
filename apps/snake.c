/* Losa OS - Snake */
#include "ui.h"
#define GW 24
#define GH 16
#define CELL 22
typedef struct { int x[GW*GH], y[GW*GH], len, dx, dy, fx, fy, score, best; bool dead; int wait; } Snake;
static void food(Snake *s){
    for(int tries=0;tries<500;tries++){
        s->fx=(int)(krand()%GW); s->fy=(int)(krand()%GH); bool ok=true;
        for(int i=0;i<s->len;i++) if(s->x[i]==s->fx&&s->y[i]==s->fy) ok=false;
        if(ok) return;
    }
}
static void reset(Snake *s){
    int best=s->best; memset(s,0,sizeof *s); s->best=best;
    s->len=3; s->dx=1; for(int i=0;i<3;i++){ s->x[i]=6-i; s->y[i]=GH/2; } food(s);
}
static void s_tick(Window *w){
    Snake *s=w->data; if(s->dead) return;
    if(++s->wait<(s->len>12?2:3)) return; s->wait=0;
    int nx=s->x[0]+s->dx, ny=s->y[0]+s->dy;
    if(nx<0||ny<0||nx>=GW||ny>=GH){ s->dead=true; wm_dirty(); return; }
    for(int i=0;i<s->len-1;i++) if(s->x[i]==nx&&s->y[i]==ny){ s->dead=true; wm_dirty(); return; }
    bool eat=(nx==s->fx&&ny==s->fy);
    if(eat&&s->len<GW*GH-1) s->len++;
    for(int i=s->len-1;i>0;i--){ s->x[i]=s->x[i-1]; s->y[i]=s->y[i-1]; }
    s->x[0]=nx; s->y[0]=ny;
    if(eat){ s->score++; if(s->score>s->best) s->best=s->score; food(s); }
    wm_dirty();
}
static void s_draw(Window *w,int cx,int cy,int cw,int ch){
    Snake *s=w->data; (void)cw; (void)ch;
    char b[64]; ksnprintf(b,sizeof b,"Score %d    Best %d    %s",s->score,s->best,s->dead?"GAME OVER - press Space":"Arrow keys to move");
    gfx_text(cx+10,cy+8,b,theme.win_text);
    int ox=cx+10, oy=cy+32; gfx_rect(ox,oy,GW*CELL,GH*CELL,RGB(24,30,28)); gfx_frame(ox-1,oy-1,GW*CELL+2,GH*CELL+2,theme.border);
    gfx_rect(ox+s->fx*CELL+3,oy+s->fy*CELL+3,CELL-6,CELL-6,RGB(230,80,80));
    for(int i=s->len-1;i>=0;i--) gfx_rect(ox+s->x[i]*CELL+1,oy+s->y[i]*CELL+1,CELL-2,CELL-2,i==0?RGB(160,240,120):RGB(70,170,90));
}
static void s_key(Window *w,int k,int m){
    Snake *s=w->data; (void)m;
    if(s->dead){ if(k==' '||k=='\n') reset(s); return; }
    if(k==KEY_UP&&s->dy==0){ s->dx=0; s->dy=-1; } else if(k==KEY_DOWN&&s->dy==0){ s->dx=0; s->dy=1; }
    else if(k==KEY_LEFT&&s->dx==0){ s->dx=-1; s->dy=0; } else if(k==KEY_RIGHT&&s->dx==0){ s->dx=1; s->dy=0; }
}
static void s_close(Window *w){ kfree(w->data); }
Window *app_snake(void){
    Window *w=wm_create_i("snake","Snake",GW*CELL+22,GH*CELL+TITLE_H+46); if(!w) return 0;
    Snake *s=kzalloc(sizeof *s); reset(s); w->data=s; w->fixed=true; w->draw=s_draw; w->on_key=s_key; w->on_tick=s_tick; w->on_close=s_close; return w;
}
