/* Losa OS - File Manager */
#include "ui.h"
#include "fs.h"

#define MAXE 256
typedef struct { char cwd[128]; FsNode *e[MAXE]; int n, sel, top, rows; uint64_t clk; int clk_idx; char msg[64]; } Files;

static void refresh(Files *f){
    FsNode *d=fs_find(f->cwd); f->n=0; if(!d||!d->dir) return;
    for(FsNode *c=d->child;c&&f->n<MAXE;c=c->next) f->e[f->n++]=c;
    for(int i=0;i<f->n;i++){            /* dirs first, then by name */
        int m=i;
        for(int j=i+1;j<f->n;j++){ FsNode *a=f->e[j],*b=f->e[m]; if((a->dir&&!b->dir)||(a->dir==b->dir&&strcmp(a->name,b->name)<0)) m=j; }
        FsNode *t=f->e[i]; f->e[i]=f->e[m]; f->e[m]=t;
    }
    if(f->sel>=f->n) f->sel=f->n-1; if(f->sel<0) f->sel=0;
}
static void go(Files *f,const char *path){ strlcpy_(f->cwd,path,sizeof f->cwd); f->sel=0; f->top=0; refresh(f); }
static void up(Files *f){ char p[128]; fs_normalize(f->cwd,"..",p,sizeof p); go(f,p); }
static void open_sel(Files *f){
    if(f->sel<0||f->sel>=f->n) return; FsNode *n=f->e[f->sel]; char p[128]; fs_path_of(n,p,sizeof p);
    if(n->dir) go(f,p); else app_notepad(p);
}
static void make_new(Files *f,bool dir){
    char p[160],nm[48]; for(int i=1;i<100;i++){
        if(i==1) ksnprintf(nm,sizeof nm,dir?"NewFolder":"NewFile.txt"); else ksnprintf(nm,sizeof nm,dir?"NewFolder%d":"NewFile%d.txt",i);
        fs_normalize(f->cwd,nm,p,sizeof p); if(!fs_find(p)) break;
    }
    if(dir) fs_create(p,true); else fs_write(p,"",0);
    refresh(f);
}
static void del_sel(Files *f){
    if(f->sel<0||f->sel>=f->n) return; char p[128]; fs_path_of(f->e[f->sel],p,sizeof p);
    if(fs_remove(p)) strlcpy_(f->msg,"Cannot delete (folder not empty?)",sizeof f->msg); else f->msg[0]=0;
    refresh(f);
}
static const char *tb[]={"Up","New Folder","New File","Delete","Open"};
static const int tbw[]={44,104,88,70,60};
static void f_draw(Window *w,int cx,int cy,int cw,int ch){
    Files *f=w->data; f->rows=(ch-30-34-24)/22;
    gfx_rect(cx,cy,cw,34,theme.bar); int x=cx+6;
    for(int i=0;i<5;i++){ ui_button(x,cy+4,tbw[i],26,tb[i],mouse_x(),mouse_y()); x+=tbw[i]+6; }
    gfx_rect(cx,cy+34,cw,24,theme.field); gfx_text(cx+8,cy+38,f->cwd,theme.win_text); gfx_rect(cx,cy+58,cw,1,theme.border);
    int y=cy+62;
    if(f->sel<f->top) f->top=f->sel; if(f->sel>=f->top+f->rows) f->top=f->sel-f->rows+1;
    for(int i=f->top;i<f->n&&i<f->top+f->rows;i++,y+=22){
        FsNode *n=f->e[i];
        if(i==f->sel) gfx_rect(cx+2,y,cw-4,22,theme.sel);
        gfx_rect(cx+10,y+4,14,14,n->dir?RGB(240,180,50):RGB(120,160,220));
        gfx_text(cx+34,y+3,n->name,theme.win_text);
        if(!n->dir){ char s[24]; ksnprintf(s,sizeof s,"%lu B",(unsigned long)n->size); gfx_text(cx+cw-gfx_text_w(s)-16,y+3,s,theme.muted); }
    }
    gfx_rect(cx,cy+ch-24,cw,24,theme.bar);
    char st[120]; ksnprintf(st,sizeof st,"%d items   %s",f->n,f->msg); gfx_text(cx+8,cy+ch-20,st,theme.win_text);
}
static void f_mouse(Window *w,int lx,int ly,int b,int ev){
    Files *f=w->data; (void)b; if(ev!=MOUSE_DOWN) return;
    if(ly<34){
        int x=6; for(int i=0;i<5;i++){ if(in_rect(lx,ly,x,4,tbw[i],26)){
            if(i==0) up(f); else if(i==1) make_new(f,true); else if(i==2) make_new(f,false); else if(i==3) del_sel(f); else open_sel(f); }
            x+=tbw[i]+6; }
        return;
    }
    if(ly>=62){
        int i=f->top+(ly-62)/22; if(i<f->n){
            uint64_t now=timer_ticks();
            if(f->sel==i && now-f->clk<45){ open_sel(f); f->clk=0; } else { f->sel=i; f->clk=now; }
        }
    }
}
static void f_key(Window *w,int k,int m){
    Files *f=w->data; (void)m;
    if(k==KEY_UP&&f->sel>0) f->sel--; else if(k==KEY_DOWN&&f->sel<f->n-1) f->sel++;
    else if(k=='\n') open_sel(f); else if(k=='\b') up(f); else if(k==KEY_DEL) del_sel(f);
    else if(k==KEY_PGUP) f->sel=f->sel>f->rows?f->sel-f->rows:0; else if(k==KEY_PGDN) f->sel=f->sel+f->rows<f->n?f->sel+f->rows:f->n-1;
}
static void f_close(Window *w){ kfree(w->data); }
Window *app_files(void){
    Window *w=wm_create_i("files","Files",640,440); if(!w) return 0;
    Files *f=kzalloc(sizeof *f); go(f,"/home/losa");
    w->data=f; w->draw=f_draw; w->on_mouse=f_mouse; w->on_key=f_key; w->on_close=f_close; return w;
}
