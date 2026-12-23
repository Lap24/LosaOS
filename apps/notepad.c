/* Losa OS - Notepad (soft-wrapped text editor, Ctrl+S saves) */
#include "ui.h"
#include "fs.h"

#define NCAP 32768
typedef struct { char *buf; int len, cur, top; char path[128]; bool dirty; char status[64]; int cols, rows, tx, ty; } Note;

static void step(char c,int cols,int *row,int *col){
    if(c=='\n'){ (*row)++; *col=0; return; }
    if(*col>=cols){ (*row)++; *col=0; }
    (*col)++;
}
static void pos_of(Note *n,int idx,int *row,int *col){
    int r=0,c=0; for(int i=0;i<idx;i++) step(n->buf[i],n->cols,&r,&c);
    if(c>=n->cols && (idx>=n->len||n->buf[idx]!='\n')){ r++; c=0; }
    *row=r; *col=c;
}
static int idx_of(Note *n,int trow,int tcol){
    int r=0,c=0,best=n->len;
    for(int i=0;i<=n->len;i++){
        int rr=r,cc=c;
        if(i<n->len && n->buf[i]!='\n' && cc>=n->cols){ rr++; cc=0; }
        if(rr==trow && cc<=tcol) best=i;
        if(rr>trow){ if(best==n->len) best=i>0?i-1:0; break; }
        if(i<n->len) step(n->buf[i],n->cols,&r,&c);
    }
    return best;
}
static void insert(Note *n,char ch){ if(n->len>=NCAP-1) return; memmove(n->buf+n->cur+1,n->buf+n->cur,(size_t)(n->len-n->cur)); n->buf[n->cur++]=ch; n->len++; n->dirty=true; }
static void save(Note *n){
    if(!n->path[0]) strlcpy_(n->path,"/home/losa/untitled.txt",sizeof n->path);
    if(fs_write(n->path,n->buf,(size_t)n->len)==0){ n->dirty=false; strlcpy_(n->status,"Saved",sizeof n->status); } else strlcpy_(n->status,"Save failed",sizeof n->status);
}
static void n_draw(Window *w,int cx,int cy,int cw,int ch){
    Note *n=w->data; n->tx=cx+8; n->ty=cy+34; n->cols=(cw-16)/CW; n->rows=(ch-34-26)/CH;
    gfx_rect(cx,cy,cw,30,theme.bar); gfx_frame(cx,cy+29,cw,1,theme.border);
    ui_button(cx+6,cy+3,64,24,"Save",mouse_x(),mouse_y()); ui_button(cx+76,cy+3,64,24,"New",mouse_x(),mouse_y());
    gfx_text(cx+152,cy+7,n->path[0]?n->path:"(untitled)",theme.win_text);
    gfx_rect(cx,cy+30,cw,ch-30,theme.field);
    int crow,ccol; pos_of(n,n->cur,&crow,&ccol);
    if(crow<n->top) n->top=crow; if(crow>=n->top+n->rows) n->top=crow-n->rows+1;
    int r=0,c=0;
    for(int i=0;i<n->len;i++){
        char ch2=n->buf[i];
        if(ch2!='\n' && c>=n->cols){ r++; c=0; }
        if(ch2!='\n' && r>=n->top && r<n->top+n->rows) gfx_char(n->tx+c*CW,n->ty+(r-n->top)*CH,ch2,theme.win_text);
        step(ch2,n->cols,&r,&c); if(c>0 && ch2!='\n') {} 
    }
    if(crow>=n->top && crow<n->top+n->rows && ((timer_ticks()/50)&1)) gfx_rect(n->tx+ccol*CW,n->ty+(crow-n->top)*CH,2,CH,theme.win_text);
    gfx_rect(cx,cy+ch-24,cw,24,theme.bar);
    char st[120]; ksnprintf(st,sizeof st,"Ln %d, Col %d   %d chars   %s%s",crow+1,ccol+1,n->len,n->dirty?"[modified] ":"",n->status);
    gfx_text(cx+8,cy+ch-22,st,theme.win_text);
}
static void n_key(Window *w,int k,int m){
    Note *n=w->data; n->status[0]=0;
    if((m&MOD_CTRL)&&(k=='s'||k=='S')){ save(n); return; }
    int row,col;
    switch(k){
    case '\b': if(n->cur>0){ memmove(n->buf+n->cur-1,n->buf+n->cur,(size_t)(n->len-n->cur)); n->cur--; n->len--; n->dirty=true; } break;
    case KEY_DEL: if(n->cur<n->len){ memmove(n->buf+n->cur,n->buf+n->cur+1,(size_t)(n->len-n->cur-1)); n->len--; n->dirty=true; } break;
    case KEY_LEFT: if(n->cur>0) n->cur--; break;
    case KEY_RIGHT: if(n->cur<n->len) n->cur++; break;
    case KEY_UP: pos_of(n,n->cur,&row,&col); if(row>0) n->cur=idx_of(n,row-1,col); break;
    case KEY_DOWN: pos_of(n,n->cur,&row,&col); n->cur=idx_of(n,row+1,col); break;
    case KEY_HOME: pos_of(n,n->cur,&row,&col); n->cur=idx_of(n,row,0); break;
    case KEY_END: pos_of(n,n->cur,&row,&col); n->cur=idx_of(n,row,9999); break;
    case KEY_PGUP: pos_of(n,n->cur,&row,&col); n->cur=idx_of(n,row>n->rows?row-n->rows:0,col); break;
    case KEY_PGDN: pos_of(n,n->cur,&row,&col); n->cur=idx_of(n,row+n->rows,col); break;
    case '\n': insert(n,'\n'); break;
    case '\t': insert(n,' '); insert(n,' '); insert(n,' '); insert(n,' '); break;
    default: if(k>=32&&k<127&&!(m&MOD_CTRL)) insert(n,(char)k);
    }
}
static void n_mouse(Window *w,int lx,int ly,int b,int ev){
    Note *n=w->data; (void)b; if(ev!=MOUSE_DOWN) return;
    if(ly<30){
        if(in_rect(lx,ly,6,3,64,24)) save(n);
        else if(in_rect(lx,ly,76,3,64,24)){ n->len=0; n->cur=0; n->path[0]=0; n->dirty=false; n->top=0; }
        return;
    }
    int row=(ly-34)/CH+n->top, col=(lx-8)/CW; if(col<0) col=0;
    n->cur=idx_of(n,row,col);
}
static void n_close(Window *w){ Note *n=w->data; kfree(n->buf); kfree(n); }
Window *app_notepad(const char *path){
    Window *w=wm_create_i("notepad","Notepad",640,420); if(!w) return 0;
    Note *n=kzalloc(sizeof *n); n->buf=kzalloc(NCAP); n->cols=60; n->rows=20;
    if(path){
        strlcpy_(n->path,path,sizeof n->path);
        FsNode *f=fs_find(path);
        if(f&&!f->dir){ n->len=(int)(f->size<NCAP-1?f->size:NCAP-1); memcpy(n->buf,f->data,(size_t)n->len); }
        char t[48]; const char *b=path; for(const char *p=path;*p;p++) if(*p=='/') b=p+1;
        ksnprintf(t,sizeof t,"Notepad - %s",b); strlcpy_(w->title,t,sizeof w->title);
    }
    w->data=n; w->draw=n_draw; w->on_key=n_key; w->on_mouse=n_mouse; w->on_close=n_close; return w;
}
