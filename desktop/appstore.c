/* Losa OS - App Store: browse the app repository, install/remove/open apps, apply updates */
#include "ui.h"
#include "repo.h"
#include "pkg.h"
#include "fs.h"

enum { T_APPS, T_INST, T_UPD, T_SYS };
typedef struct {
    int tab, sel, top, rows;
    RepoApp app[REPO_MAX]; int napp;
    Package pk[PKG_MAX]; int npk;
    SysUpdate up[8]; int nup;
    int view[REPO_MAX+PKG_MAX+8]; int nview;       /* indices into the active list */
    char q[24]; int qn; char msg[110];
} Store;
static const char *tabs[4]={ "Apps","Installed","Updates","System" };

static void reload(Store *s){
    s->napp=repo_list(s->app,REPO_MAX); s->npk=pkg_load("/etc/packages.idk",s->pk,PKG_MAX); s->nup=sys_updates(s->up,8);
}
static bool match(const char *name,const char *desc,const char *q,int qn){
    if(!qn) return true; char a[130]; int k=0;
    for(const char *p=name;*p&&k<60;p++) a[k++]=(*p>='A'&&*p<='Z')?*p+32:*p; a[k++]=' ';
    for(const char *p=desc;*p&&k<128;p++) a[k++]=(*p>='A'&&*p<='Z')?*p+32:*p; a[k]=0;
    char b[24]; for(k=0;k<qn;k++) b[k]=(q[k]>='A'&&q[k]<='Z')?q[k]+32:q[k]; b[k]=0;
    for(int i=0;a[i];i++) if(!strncmp(a+i,b,(size_t)qn)) return true; return false;
}
static void rebuild(Store *s){
    s->nview=0;
    if(s->tab==T_APPS||s->tab==T_INST){ for(int i=0;i<s->napp;i++){ bool in=repo_installed(s->app[i].id,0,0);
        if(s->tab==T_INST&&!in) continue; if(match(s->app[i].name,s->app[i].desc,s->q,s->qn)) s->view[s->nview++]=i; } }
    else if(s->tab==T_UPD){ for(int i=0;i<s->napp;i++) if(repo_has_update(&s->app[i])) s->view[s->nview++]=i; for(int i=0;i<s->nup;i++) s->view[s->nview++]=1000+i; }
    else { for(int i=0;i<s->npk;i++) if(match(s->pk[i].name,s->pk[i].desc,s->q,s->qn)) s->view[s->nview++]=i; }
    if(s->sel>=s->nview) s->sel=s->nview-1; if(s->sel<0) s->sel=0; if(s->top>s->sel) s->top=s->sel;
}
static const char *pk_state(const Package *p,char *st){
    if(!strncmp(p->source,"builtin:",8)){ const char *b=p->source+8; if(!strcmp(b,"kernel")||!strcmp(b,"drivers")||!strcmp(b,"desktop")){ strlcpy_(st,"Core",16); return 0; } strlcpy_(st,"Built-in",16); return "Open"; }
    if(!strncmp(p->source,"apt:",4)){ strlcpy_(st,"Linux app",16); return 0; }
    strlcpy_(st,"Repo",16); return 0;
}
static void do_action(Store *s,int row){
    int v=s->view[row]; char m[110];
    if(s->tab==T_SYS){ char st[16]; const char *a=pk_state(&s->pk[v],st); if(a&&!strcmp(a,"Open")) app_launch(s->pk[v].source+8);
        else if(!strncmp(s->pk[v].source,"apt:",4)) strlcpy_(s->msg,"Linux packages need a Linux userland - not runnable on Losa OS yet.",sizeof s->msg); return; }
    if(s->tab==T_UPD&&v>=1000){ sys_apply(s->up[v-1000].file,m,sizeof m); strlcpy_(s->msg,m,sizeof s->msg); reload(s); theme_apply(); return; }
    RepoApp *a=&s->app[v]; bool in=repo_installed(a->id,0,0);
    if(!in||s->tab==T_UPD){ repo_install(a->id,m,sizeof m); strlcpy_(s->msg,m,sizeof s->msg); }
    else { char path[40]; ksnprintf(path,sizeof path,"las:/apps/%s.las",a->id); app_launch(path); }
}
static void s_draw(Window *w,int cx,int cy,int cw,int ch){
    Store *s=w->data; int mx=mouse_x(), my=mouse_y(); rebuild(s);
    gfx_gradient(cx,cy,cw,46,theme.accent,theme.accent_dark);
    for(int i=0;i<4;i++){ int x=cx+14+i*104; if(i==s->tab){ gfx_rrect(x,cy+8,98,30,8,RGB(255,255,255)); gfx_text_center(x,cy+15,98,tabs[i],theme.accent_dark); } else gfx_text_center(x,cy+15,98,tabs[i],RGB(255,255,255)); }
    char hdr[40]; ksnprintf(hdr,sizeof hdr,"%d apps",s->napp); gfx_text(cx+cw-gfx_text_w(hdr)-16,cy+15,hdr,RGB(255,255,255));
    gfx_rrect(cx+12,cy+54,cw-24,28,7,theme.border); gfx_rrect(cx+13,cy+55,cw-26,26,6,theme.field);
    if(s->qn) gfx_text(cx+22,cy+60,s->q,theme.win_text); else gfx_text(cx+22,cy+60,"Type to search...",theme.muted);
    if(s->tab==T_UPD) ui_button(cx+cw-132,cy+55,116,26,"Update all",mx,my);
    int list_y=cy+90, rh=56; s->rows=(ch-90-34)/rh; if(s->rows<1) s->rows=1;
    if(s->sel<s->top) s->top=s->sel; if(s->sel>=s->top+s->rows) s->top=s->sel-s->rows+1;
    if(!s->nview){ const char *e=s->tab==T_UPD?"Everything is up to date.":s->tab==T_INST?"No apps installed yet - open the Apps tab.":s->napp?"No results.":"The app repository is empty."; gfx_text_center(cx,list_y+40,cw,e,theme.muted); }
    for(int k=0;k<s->rows&&s->top+k<s->nview;k++){
        int row=s->top+k, v=s->view[row], y=list_y+k*rh; char title[64],desc[100],btn[12]; btn[0]=0; char st[16]; st[0]=0; const char *icon="app:?";
        if(row==s->sel) gfx_rrect(cx+8,y,cw-16,rh-4,9,theme.sel);
        if(s->tab==T_SYS){ Package *p=&s->pk[v]; ksnprintf(title,sizeof title,"%s  %s",p->name,p->version); strlcpy_(desc,p->desc,sizeof desc); const char *a=pk_state(p,st); if(a) strlcpy_(btn,a,sizeof btn); icon=!strncmp(p->source,"builtin:",8)?p->source+8:"app:Linux"; if(!strncmp(p->source,"builtin:",8)){ const char *b=p->source+8; if(!strcmp(b,"kernel")||!strcmp(b,"drivers")||!strcmp(b,"desktop")) icon="about"; } }
        else if(s->tab==T_UPD&&v>=1000){ SysUpdate *u=&s->up[v-1000]; ksnprintf(title,sizeof title,"Losa OS %s",u->version); ksnprintf(desc,sizeof desc,"System update file: %s",u->file); strlcpy_(btn,"Install",sizeof btn); icon="installer"; }
        else { RepoApp *a=&s->app[v]; char iv[16]; bool in=repo_installed(a->id,iv,sizeof iv); static char ic[40]; ksnprintf(ic,sizeof ic,"app:%s",a->name); icon=ic;
            ksnprintf(title,sizeof title,"%s  %s",a->name,a->version); ksnprintf(desc,sizeof desc,"%s - %s",a->category,a->desc);
            strlcpy_(btn,s->tab==T_UPD?"Update":in?"Open":"Install",sizeof btn); if(in&&s->tab==T_INST) { } }
        gfx_icon(icon,cx+18,y+6,40); gfx_text(cx+70,y+8,title,theme.win_text); gfx_clip(cx+70,y,cw-70-130,rh); gfx_text(cx+70,y+28,desc,theme.muted); gfx_noclip();
        if(btn[0]) ui_button(cx+cw-112,y+10,96,30,btn,mx,my);
        if(s->tab==T_INST){ ui_button(cx+cw-214,y+10,92,30,"Remove",mx,my); }
    }
    gfx_rect(cx,cy+ch-30,cw,30,theme.bar);
    gfx_text(cx+12,cy+ch-23,s->msg[0]?s->msg:repo_source_note(),theme.muted);
}
static void s_mouse(Window *w,int lx,int ly,int b,int ev){
    Store *s=w->data; (void)b; if(ev!=MOUSE_DOWN) return; int cw=w->w-2;
    if(ly<46){ for(int i=0;i<4;i++) if(in_rect(lx,ly,14+i*104,8,98,30)){ s->tab=i; s->sel=0; s->top=0; s->msg[0]=0; reload(s); } return; }
    if(s->tab==T_UPD && in_rect(lx,ly,cw-132,55,116,26)){ char m[110]; repo_upgrade_all(m,sizeof m); strlcpy_(s->msg,m,sizeof s->msg); return; }
    if(ly<90) return;
    int k=(ly-90)/56; int row=s->top+k; if(k>=s->rows||row>=s->nview) return; s->sel=row;
    if(s->tab==T_INST && in_rect(lx,ly,cw-214,90+k*56+10,92,30)){ char m[110]; repo_remove(s->app[s->view[row]].id,m,sizeof m); strlcpy_(s->msg,m,sizeof s->msg); return; }
    if(in_rect(lx,ly,cw-112,90+k*56+10,96,30)) do_action(s,row);
}
static void s_key(Window *w,int k,int m){
    Store *s=w->data; (void)m;
    if(k==KEY_UP&&s->sel>0) s->sel--; else if(k==KEY_DOWN&&s->sel<s->nview-1) s->sel++;
    else if(k==KEY_PGUP) s->sel=s->sel>s->rows?s->sel-s->rows:0; else if(k==KEY_PGDN) s->sel=s->sel+s->rows<s->nview?s->sel+s->rows:s->nview-1;
    else if(k=='\n'&&s->nview) do_action(s,s->sel);
    else if(k=='\b'){ if(s->qn) s->q[--s->qn]=0; s->sel=0; s->top=0; }
    else if(k>=32&&k<127&&s->qn<20){ s->q[s->qn++]=(char)k; s->q[s->qn]=0; s->sel=0; s->top=0; }
}
static void s_close(Window *w){ kfree(w->data); }
Window *app_store(void){
    Window *w=wm_create_i("store","App Store",740,500); if(!w) return 0;
    Store *s=kzalloc(sizeof *s); reload(s);
    w->data=s; w->draw=s_draw; w->on_mouse=s_mouse; w->on_key=s_key; w->on_close=s_close; return w;
}
