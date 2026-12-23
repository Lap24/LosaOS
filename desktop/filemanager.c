/* Losa OS - File Manager: places sidebar, rename, copy/paste, open by type */
#include "ui.h"
#include "fs.h"

#define MAXE 256
typedef struct { char cwd[128]; FsNode *e[MAXE]; int n, sel, top, rows; uint64_t clk; char msg[72]; } Files;
static char clip[128];
static const struct { const char *name, *path; } places[4]={ {"Home","/home/losa"}, {"Pictures","/home/losa/Pictures"}, {"Apps","/apps"}, {"System","/"} };

static void refresh(Files *f){
    FsNode *d=fs_find(f->cwd); f->n=0; if(!d||!d->dir) return;
    for(FsNode *c=d->child;c&&f->n<MAXE;c=c->next) f->e[f->n++]=c;
    for(int i=0;i<f->n;i++){
        int m=i;
        for(int j=i+1;j<f->n;j++){ FsNode *a=f->e[j],*b=f->e[m]; if((a->dir&&!b->dir)||(a->dir==b->dir&&strcmp(a->name,b->name)<0)) m=j; }
        FsNode *t=f->e[i]; f->e[i]=f->e[m]; f->e[m]=t;
    }
    if(f->sel>=f->n) f->sel=f->n-1; if(f->sel<0) f->sel=0;
}
static void go(Files *f,const char *path){ if(!fs_find(path)) fs_create(path,true); strlcpy_(f->cwd,path,sizeof f->cwd); f->sel=0; f->top=0; refresh(f); }
static void up(Files *f){ char p[128]; fs_normalize(f->cwd,"..",p,sizeof p); go(f,p); }
static bool ends(const char *n,const char *e){ size_t a=strlen(n),b=strlen(e); if(a<b) return false; for(size_t i=0;i<b;i++){ char c=n[a-b+i]; if(c>='A'&&c<='Z') c+=32; if(c!=e[i]) return false; } return true; }
static void open_sel(Files *f){
    if(f->sel<0||f->sel>=f->n) return; FsNode *n=f->e[f->sel]; char p[128]; fs_path_of(n,p,sizeof p);
    if(n->dir) go(f,p);
    else if(ends(n->name,".bmp")) app_viewer(p);
    else if(ends(n->name,".las")){ char id[140]; ksnprintf(id,sizeof id,"las:%s",p); app_launch(id); }
    else app_notepad(p);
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
typedef struct { char path[128]; } RenCtx;
static void ren_cb(const char *text,void *ctx){
    RenCtx *r=ctx; if(fs_rename(r->path,text)) wm_toast("Rename failed (name exists or invalid)"); else wm_toast("Renamed"); kfree(r);
}
static void rename_sel(Files *f){
    if(f->sel<0||f->sel>=f->n) return; RenCtx *r=kzalloc(sizeof *r); fs_path_of(f->e[f->sel],r->path,sizeof r->path);
    wm_prompt("Rename","New name:",f->e[f->sel]->name,ren_cb,r);
}
static int copy_rec(const char *src,const char *dstdir,int depth){
    FsNode *n=fs_find(src); if(!n||depth>8) return -1; char dst[160]; ksnprintf(dst,sizeof dst,"%s%s%s",dstdir,strcmp(dstdir,"/")?"/":"",n->name);
    while(fs_find(dst)){ size_t l=strlen(dst); if(l+6<sizeof dst) strlcpy_(dst+l,"-copy",sizeof dst-l); else break; }
    if(n->dir){ fs_create(dst,true); for(FsNode *c=n->child;c;c=c->next){ char cp[160]; fs_path_of(c,cp,sizeof cp); copy_rec(cp,dst,depth+1); } return 0; }
    return fs_write(dst,n->data?n->data:(uint8_t*)"",n->size);
}
static void tb_action(Files *f,int i){
    if(i==0) up(f); else if(i==1) make_new(f,true); else if(i==2) make_new(f,false); else if(i==3) rename_sel(f);
    else if(i==4){ if(f->sel<f->n){ fs_path_of(f->e[f->sel],clip,sizeof clip); strlcpy_(f->msg,"Copied",sizeof f->msg); } }
    else if(i==5){ if(!clip[0]) strlcpy_(f->msg,"Nothing to paste",sizeof f->msg); else { copy_rec(clip,f->cwd,0); refresh(f); strlcpy_(f->msg,"Pasted",sizeof f->msg); } }
    else if(i==6) del_sel(f);
}
static const char *tb[]={"Up","New Folder","New File","Rename","Copy","Paste","Delete"};
static const int tbw[]={44,104,88,76,60,62,70};
#define SB 132
static void f_draw(Window *w,int cx,int cy,int cw,int ch){
    Files *f=w->data; f->rows=(ch-34-26-24)/26; refresh(f);
    gfx_rect(cx,cy,cw,34,theme.bar); int x=cx+6;
    for(int i=0;i<7;i++){ ui_button(x,cy+4,tbw[i],26,tb[i],mouse_x(),mouse_y()); x+=tbw[i]+6; }
    gfx_rect(cx,cy+34,cw,26,theme.field); gfx_text(cx+10,cy+39,f->cwd,theme.win_text); gfx_rect(cx,cy+60,cw,1,theme.border);
    gfx_rect(cx,cy+61,SB,ch-61-24,theme.bar); gfx_text_small(cx+14,cy+70,"PLACES",theme.muted);
    for(int i=0;i<4;i++){ int y=cy+90+i*34; bool on=!strcmp(f->cwd,places[i].path);
        if(on) gfx_rrect(cx+8,y,SB-16,30,8,theme.sel); gfx_icon(i==1?"viewer":i==2?"store":"files",cx+16,y+5,20); gfx_text(cx+44,y+7,places[i].name,theme.win_text); }
    int y=cy+64, lx=cx+SB+4;
    if(f->sel<f->top) f->top=f->sel; if(f->sel>=f->top+f->rows) f->top=f->sel-f->rows+1;
    for(int i=f->top;i<f->n&&i<f->top+f->rows;i++,y+=26){
        FsNode *n=f->e[i];
        if(i==f->sel) gfx_rrect(lx,y,cw-SB-12,24,7,theme.sel);
        Color ic=n->dir?RGB(240,180,50):ends(n->name,".bmp")?RGB(90,170,230):ends(n->name,".las")?RGB(120,200,110):RGB(150,160,190);
        gfx_rrect(lx+8,y+4,16,16,4,ic);
        gfx_text(lx+34,y+4,n->name,theme.win_text);
        if(!n->dir){ char s[24]; if(n->size>=10240) ksnprintf(s,sizeof s,"%lu KB",(unsigned long)(n->size>>10)); else ksnprintf(s,sizeof s,"%lu B",(unsigned long)n->size); gfx_text(cx+cw-gfx_text_w(s)-24,y+4,s,theme.muted); }
    }
    gfx_rect(cx,cy+ch-24,cw,24,theme.bar);
    char st[120]; ksnprintf(st,sizeof st,"%d items   %s",f->n,f->msg); gfx_text(cx+SB+8,cy+ch-21,st,theme.muted);
}
static void f_mouse(Window *w,int lx,int ly,int b,int ev){
    Files *f=w->data; (void)b; if(ev!=MOUSE_DOWN) return;
    if(ly<34){ int x=6; for(int i=0;i<7;i++){ if(in_rect(lx,ly,x,4,tbw[i],26)) tb_action(f,i); x+=tbw[i]+6; } return; }
    if(lx<SB&&ly>=89){ int i=(ly-89)/34; if(i>=0&&i<4) go(f,places[i].path); return; }
    if(ly>=64&&lx>=SB){
        int i=f->top+(ly-64)/26; if(i<f->n){
            uint64_t now=timer_ticks();
            if(f->sel==i && now-f->clk<45){ open_sel(f); f->clk=0; } else { f->sel=i; f->clk=now; }
        }
    }
}
static void f_key(Window *w,int k,int m){
    Files *f=w->data; (void)m;
    if(k==KEY_UP&&f->sel>0) f->sel--; else if(k==KEY_DOWN&&f->sel<f->n-1) f->sel++;
    else if(k=='\n') open_sel(f); else if(k=='\b') up(f); else if(k==KEY_DEL) del_sel(f);
    else if((m&MOD_CTRL)&&(k=='c')) tb_action(f,4); else if((m&MOD_CTRL)&&(k=='v')) tb_action(f,5);
    else if(k==KEY_PGUP) f->sel=f->sel>f->rows?f->sel-f->rows:0; else if(k==KEY_PGDN) f->sel=f->sel+f->rows<f->n?f->sel+f->rows:f->n-1;
}
static void f_close(Window *w){ kfree(w->data); }
Window *app_files(void){
    Window *w=wm_create_i("files","Files",720,470); if(!w) return 0;
    Files *f=kzalloc(sizeof *f); go(f,"/home/losa");
    w->data=f; w->draw=f_draw; w->on_mouse=f_mouse; w->on_key=f_key; w->on_close=f_close; return w;
}
