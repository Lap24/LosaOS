/* Losa OS - Calculator (64-bit integer arithmetic) */
#include "ui.h"

typedef struct { long long acc, cur; char op; bool fresh, err; } Calc;
static const char *keys[5][4]={ {"7","8","9","/"}, {"4","5","6","*"}, {"1","2","3","-"}, {"0","C","=","+"}, {"<","","",""} };

static void apply(Calc *c){
    switch(c->op){
    case '+': c->acc+=c->cur; break; case '-': c->acc-=c->cur; break; case '*': c->acc*=c->cur; break;
    case '/': if(c->cur==0) c->err=true; else c->acc/=c->cur; break;
    default: c->acc=c->cur;
    }
    c->cur=c->acc;
}
static void press(Calc *c,char k){
    if(c->err && k!='C') return;
    if(k>='0'&&k<='9'){ if(c->fresh){ c->cur=0; c->fresh=false; } if(c->cur<100000000000000LL) c->cur=c->cur*10+(k-'0'); }
    else if(k=='C'){ c->acc=c->cur=0; c->op=0; c->fresh=false; c->err=false; }
    else if(k=='<'){ c->cur/=10; }
    else if(k=='='){ apply(c); c->op=0; c->fresh=true; }
    else if(k=='+'||k=='-'||k=='*'||k=='/'){ if(!c->fresh) apply(c); c->op=k; c->fresh=true; }
}
static void c_draw(Window *w,int cx,int cy,int cw,int ch){
    Calc *c=w->data; (void)ch;
    gfx_rect(cx+12,cy+12,cw-24,48,RGB(20,24,32)); char b[40];
    if(c->err) strlcpy_(b,"Error",sizeof b); else ksnprintf(b,sizeof b,"%lld",c->cur);
    gfx_text_big(cx+cw-24-(int)strlen(b)*16,cy+20,b,RGB(120,230,150));
    for(int r=0;r<5;r++) for(int k=0;k<4;k++) if(keys[r][k][0]) ui_button(cx+12+k*70,cy+72+r*48,64,42,keys[r][k],mouse_x(),mouse_y());
}
static void c_mouse(Window *w,int lx,int ly,int b,int ev){
    Calc *c=w->data; (void)b; if(ev!=MOUSE_DOWN) return;
    for(int r=0;r<5;r++) for(int k=0;k<4;k++) if(keys[r][k][0] && in_rect(lx,ly,12+k*70,72+r*48,64,42)) press(c,keys[r][k][0]);
}
static void c_key(Window *w,int k,int m){
    (void)m; Calc *c=w->data;
    if(k=='\n') k='='; else if(k=='\b') k='<'; else if(k=='c') k='C';
    if(k<128 && (k=='C'||k=='<'||k=='='||(k>='0'&&k<='9')||k=='+'||k=='-'||k=='*'||k=='/')) press(c,(char)k);
}
static void c_close(Window *w){ kfree(w->data); }
Window *app_calc(void){
    Window *w=wm_create_i("calc","Calculator",300,384); if(!w) return 0;
    w->data=kzalloc(sizeof(Calc)); w->fixed=true; w->draw=c_draw; w->on_mouse=c_mouse; w->on_key=c_key; w->on_close=c_close; return w;
}
