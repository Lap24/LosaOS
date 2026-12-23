/* Losa OS - Terminal with a small built-in shell */
#include "ui.h"
#include "fs.h"
#include "pkg.h"
#include "repo.h"

#define TL 200
#define TC 120
typedef struct {
    char lines[TL][TC]; int count, col;
    char input[120]; int inlen; char cwd[128];
    char hist[16][120]; int nhist, hpos;
} Term;

static void newline(Term *t){
    if(t->count==TL-1){ memmove(t->lines[0],t->lines[1],(TL-1)*TC); memset(t->lines[TL-1],0,TC); }
    else t->count++;
    t->col=0;
}
static void tputc(Term *t,char c){
    if(c=='\n'){ newline(t); return; }
    if(c=='\r') return;
    if(t->col>=TC-1) newline(t);
    t->lines[t->count][t->col++]=c;
}
static void tputs(Term *t,const char *s){ while(*s) tputc(t,*s++); }
static void tprintf(Term *t,const char *fmt,...){ char b[256]; va_list ap; va_start(ap,fmt); kvsnprintf(b,sizeof b,fmt,ap); va_end(ap); tputs(t,b); }

static void prompt_str(Term *t,char *out,size_t n){
    const char *p=t->cwd; char sh[140];
    if(!strncmp(p,"/home/losa",10)&&(p[10]==0||p[10]=='/')){ ksnprintf(sh,sizeof sh,"~%s",p+10); p=sh; }
    ksnprintf(out,n,"losa@losa:%s$ ",p);
}
static int tokenize(char *s,char **argv,int max){
    int n=0;
    while(*s&&n<max){ while(*s==' ') s++; if(!*s) break; argv[n++]=s; while(*s&&*s!=' ') s++; if(*s) *s++=0; }
    return n;
}
static void abs_path(Term *t,const char *p,char *out){ fs_normalize(t->cwd,p,out,128); }

static void cmd_ls(Term *t,const char *arg){
    char p[128]; abs_path(t,arg?arg:".",p); FsNode *d=fs_find(p);
    if(!d){ tprintf(t,"ls: %s: no such file or directory\n",p); return; }
    if(!d->dir){ tprintf(t,"%s\n",d->name); return; }
    for(FsNode *c=d->child;c;c=c->next) tprintf(t,"%s%s   ",c->name,c->dir?"/":"");
    tputs(t,"\n");
}
static void cmd_neofetch(Term *t){
    char v[13],b[49]; cpu_vendor(v); cpu_brand(b); uint64_t s=timer_ticks()/TIMER_HZ;
    tputs(t,"\n");
    tprintf(t,"   _                     OS:      %s %s (%s)\n",LOSA_NAME,LOSA_VERSION,LOSA_CODENAME);
    tprintf(t,"  | |    ___  ___  __ _  Kernel:  losa-kernel x86_64\n");
    tprintf(t,"  | |   / _ \\/ __|/ _` | CPU:     %s\n",b);
    tprintf(t,"  | |__| (_) \\__ \\ (_| | Memory:  %lu MiB usable\n",(unsigned long)(g_boot.mem_usable>>20));
    tprintf(t,"  |_____\\___/|___/\\__,_| Display: %ux%u\n",g_boot.fb_w,g_boot.fb_h);
    tprintf(t,"                         Uptime:  %lum %lus\n\n",(unsigned long)(s/60),(unsigned long)(s%60));
}

static void cmd_apt(Term *t,int argc,char **argv){
    static RepoApp list[REPO_MAX]; char m[140];
    if(argc<2||!strcmp(argv[1],"help")){ tputs(t,"usage: apt update | list | search <word> | show <app> | install <app>... | remove <app>... | upgrade\n"); return; }
    const char *c=argv[1]; int n=repo_list(list,REPO_MAX);
    if(!strcmp(c,"update")){ tprintf(t,"Reading package lists... %d app(s) available\n%s\n",n,repo_source_note()); }
    else if(!strcmp(c,"list")||!strcmp(c,"search")){
        const char *q=argc>2?argv[2]:0; int shown=0;
        for(int i=0;i<n;i++){
            if(q){ bool ok=false; for(int k=0;list[i].name[k]&&!ok;k++) if(!strncmp(list[i].name+k,q,strlen(q))) ok=true;
                   for(int k=0;list[i].id[k]&&!ok;k++) if(!strncmp(list[i].id+k,q,strlen(q))) ok=true;
                   for(int k=0;list[i].desc[k]&&!ok;k++) if(!strncmp(list[i].desc+k,q,strlen(q))) ok=true; if(!ok) continue; }
            tprintf(t,"%-12s %-8s %s%s\n",list[i].id,list[i].version,list[i].desc,repo_installed(list[i].id,0,0)?"  [installed]":""); shown++; }
        if(!shown) tputs(t,"no matching apps\n");
    }
    else if(!strcmp(c,"show")){ for(int i=0;i<n;i++) if(argc>2&&!strcmp(list[i].id,argv[2])){ tprintf(t,"Package: %s\nName: %s\nVersion: %s\nSection: %s\nFilename: %s\nDescription: %s\n",list[i].id,list[i].name,list[i].version,list[i].category,list[i].file,list[i].desc); return; } tputs(t,"E: no such app\n"); }
    else if(!strcmp(c,"install")||!strcmp(c,"remove")){
        if(argc<3){ tputs(t,"E: no app names given\n"); return; }
        for(int a=2;a<argc;a++){
            if(!strcmp(c,"install")){
                Package pk[PKG_MAX]; int np=pkg_load("/etc/packages.idk",pk,PKG_MAX); bool linux_pkg=false;
                bool in_repo=false; for(int i=0;i<n;i++) if(!strcmp(list[i].id,argv[a])) in_repo=true;
                if(!in_repo) for(int i=0;i<np;i++) if(!strcmp(pk[i].name,argv[a])){
                    if(!strncmp(pk[i].source,"apt:",4)){ tprintf(t,"%s -> Linux package '%s': Losa OS has no Linux userland yet, so it cannot run it.\n",argv[a],pk[i].source+4); linux_pkg=true; }
                    else if(!strncmp(pk[i].source,"builtin:",8)){ tprintf(t,"%s is part of the base system.\n",argv[a]); linux_pkg=true; } }
                if(linux_pkg) continue;
                if(a==2) tputs(t,"Reading package lists... Done\n");
                repo_install(argv[a],m,sizeof m); tprintf(t,"%s\n",m);
            } else { repo_remove(argv[a],m,sizeof m); tprintf(t,"%s\n",m); }
        }
    }
    else if(!strcmp(c,"upgrade")){ repo_upgrade_all(m,sizeof m); tprintf(t,"%s\n",m); }
    else tprintf(t,"E: invalid operation %s\n",c);
}
static void cmd_update(Term *t,int argc,char **argv){
    static SysUpdate up[8]; char m[140]; int n=sys_updates(up,8);
    if(argc>1&&!strcmp(argv[1],"apply")){ if(!n){ tputs(t,"nothing to apply\n"); return; } for(int i=0;i<n;i++){ sys_apply(up[i].file,m,sizeof m); tprintf(t,"%s: %s\n",up[i].file,m); } return; }
    tprintf(t,"Losa OS %s installed.\n",sys_version());
    if(!n) tputs(t,"No newer update files in /var/lib/losa/updates.\n"); for(int i=0;i<n;i++) tprintf(t,"  update available: %s (run 'update apply')\n",up[i].version);
}

static void tree_rec(Term *t,FsNode *d,int depth){
    for(FsNode *c=d->child;c;c=c->next){ for(int i=0;i<depth;i++) tputs(t,"   "); tprintf(t,"%s%s\n",c->name,c->dir?"/":""); if(c->dir&&depth<4) tree_rec(t,c,depth+1); }
}
static void cmd_more(Term *t,int argc,char **argv,bool *handled){
    const char *c=argv[0]; char p[128],q[128]; *handled=true;
    if(!strcmp(c,"cp")||!strcmp(c,"mv")){
        if(argc<3){ tprintf(t,"usage: %s <from> <to>\n",c); return; } abs_path(t,argv[1],p); abs_path(t,argv[2],q); FsNode *n=fs_find(p); if(!n){ tprintf(t,"%s: %s: no such file\n",c,p); return; }
        if(!strcmp(c,"mv")){ if(fs_move(p,q)) tputs(t,"mv: cannot move\n"); return; }
        if(n->dir){ tputs(t,"cp: directories not supported (use the Files app)\n"); return; }
        FsNode *d=fs_find(q); if(d&&d->dir){ char nq[160]; ksnprintf(nq,sizeof nq,"%s/%s",q,n->name); strlcpy_(q,nq,sizeof q); }
        if(fs_write(q,n->data?n->data:(uint8_t*)"",n->size)) tputs(t,"cp: failed\n");
    }
    else if(!strcmp(c,"grep")){
        if(argc<3){ tputs(t,"usage: grep <text> <file>\n"); return; } abs_path(t,argv[2],p); const char *tx=fs_text(p); if(!tx){ tputs(t,"grep: cannot read\n"); return; }
        size_t pl=strlen(argv[1]); const char *l=tx; int ln=1;
        while(*l){ const char *e=l; while(*e&&*e!='\n') e++; bool hit=false; for(const char *s2=l;s2+pl<=e&&!hit;s2++) if(!strncmp(s2,argv[1],pl)) hit=true;
            if(hit){ tprintf(t,"%d: ",ln); for(const char *s2=l;s2<e;s2++) tputc(t,*s2); tputc(t,'\n'); } l=*e?e+1:e; ln++; }
    }
    else if(!strcmp(c,"wc")){ if(argc<2){ tputs(t,"usage: wc <file>\n"); return; } abs_path(t,argv[1],p); FsNode *f=fs_find(p); if(!f||f->dir){ tputs(t,"wc: cannot read\n"); return; }
        int lines=0,words=0; bool in=false; for(size_t i=0;i<f->size;i++){ char ch=(char)f->data[i]; if(ch=='\n') lines++; if(ch==' '||ch=='\n'||ch=='\t') in=false; else if(!in){ in=true; words++; } }
        tprintf(t,"%d lines  %d words  %lu bytes  %s\n",lines,words,(unsigned long)f->size,argv[1]); }
    else if(!strcmp(c,"head")){ if(argc<2){ tputs(t,"usage: head <file>\n"); return; } abs_path(t,argv[1],p); const char *tx=fs_text(p); if(!tx){ tputs(t,"head: cannot read\n"); return; }
        int ln=0; for(const char *s2=tx;*s2&&ln<10;s2++){ tputc(t,*s2); if(*s2=='\n') ln++; } tputc(t,'\n'); }
    else if(!strcmp(c,"tree")){ abs_path(t,argc>1?argv[1]:".",p); FsNode *d=fs_find(p); if(!d){ tputs(t,"tree: no such directory\n"); return; } tprintf(t,"%s\n",p); tree_rec(t,d,1); }
    else if(!strcmp(c,"run")){ if(argc<2){ tputs(t,"usage: run <file.las>\n"); return; } abs_path(t,argv[1],p); char id[140]; ksnprintf(id,sizeof id,"las:%s",p); app_launch(id); }
    else if(!strcmp(c,"ver")||!strcmp(c,"version")) tprintf(t,"%s %s \"%s\"\n",LOSA_NAME,LOSA_VERSION,LOSA_CODENAME);
    else if(!strcmp(c,"shot")){ char o[96]; tputs(t,gfx_save_screenshot(o,sizeof o)?"saved ":"screenshot failed"); if(strlen(o)) tputs(t,o); tputc(t,'\n'); }
    else if(!strcmp(c,"toast")){ char m[100]; m[0]=0; for(int i=1;i<argc;i++){ size_t l=strlen(m); ksnprintf(m+l,sizeof m-l,"%s%s",i>1?" ":"",argv[i]); } wm_toast(m); }
    else *handled=false;
}
static void run(Term *t,char *line){
    char *argv[16]; char copy[120]; strlcpy_(copy,line,sizeof copy);
    int argc=tokenize(copy,argv,16); if(!argc) return;
    const char *c=argv[0]; char p[128];
    if(!strcmp(c,"help")){
        tputs(t,"Commands: help clear echo ls cd pwd cat mkdir touch rm edit open\n"
                "          mem uname uptime date lspci lsblk dmesg neofetch theme apt update\n"
                "          whoami hostname reboot shutdown\n"
                "Redirect:  echo text > /path/file   (or >> to append)\n"
                "Apps:      open files|terminal|notepad|store|calc|snake|online|settings|about\n"
                "Software:  apt install <app>   apt search <word>   update apply\n");
    } else if(!strcmp(c,"clear")){ t->count=0; t->col=0; memset(t->lines,0,sizeof t->lines); }
    else if(!strcmp(c,"echo")){
        char out[120]; out[0]=0; int end=argc; const char *redir=0; bool app=false;
        if(argc>=3 && (!strcmp(argv[argc-2],">")||!strcmp(argv[argc-2],">>"))){ redir=argv[argc-1]; app=argv[argc-2][1]=='>'; end=argc-2; }
        for(int i=1;i<end;i++){ size_t l=strlen(out); ksnprintf(out+l,sizeof out-l,"%s%s",i>1?" ":"",argv[i]); }
        if(redir){ abs_path(t,redir,p); size_t l=strlen(out); out[l]='\n'; out[l+1]=0; if(app?fs_append(p,out,strlen(out)):fs_write(p,out,strlen(out))) tputs(t,"echo: cannot write\n"); }
        else tprintf(t,"%s\n",out);
    }
    else if(!strcmp(c,"ls")) cmd_ls(t,argc>1?argv[1]:0);
    else { bool h; cmd_more(t,argc,argv,&h); if(h) return; goto rest; }
    return;
    rest:
    if(0){}
    else if(!strcmp(c,"pwd")) tprintf(t,"%s\n",t->cwd);
    else if(!strcmp(c,"cd")){
        abs_path(t,argc>1?argv[1]:"/home/losa",p); FsNode *d=fs_find(p);
        if(d&&d->dir) strlcpy_(t->cwd,p,sizeof t->cwd); else tprintf(t,"cd: %s: not a directory\n",p);
    }
    else if(!strcmp(c,"cat")){
        if(argc<2){ tputs(t,"usage: cat <file>\n"); return; }
        abs_path(t,argv[1],p); FsNode *f=fs_find(p);
        if(!f||f->dir){ tprintf(t,"cat: %s: cannot read\n",p); return; }
        for(size_t i=0;i<f->size;i++) tputc(t,(char)f->data[i]);
        if(f->size&&f->data[f->size-1]!='\n') tputc(t,'\n');
    }
    else if(!strcmp(c,"mkdir")){ if(argc<2) tputs(t,"usage: mkdir <dir>\n"); else { abs_path(t,argv[1],p); fs_create(p,true); } }
    else if(!strcmp(c,"touch")){ if(argc<2) tputs(t,"usage: touch <file>\n"); else { abs_path(t,argv[1],p); if(!fs_find(p)) fs_write(p,"",0); } }
    else if(!strcmp(c,"rm")){ if(argc<2) tputs(t,"usage: rm <path>\n"); else { abs_path(t,argv[1],p); if(fs_remove(p)) tputs(t,"rm: cannot remove (missing or directory not empty)\n"); } }
    else if(!strcmp(c,"edit")){ abs_path(t,argc>1?argv[1]:"untitled.txt",p); Window *w=app_notepad(p); if(w) wm_focus(w); }
    else if(!strcmp(c,"open")){ if(argc<2) tputs(t,"usage: open <app>\n"); else app_launch(argv[1]); }
    else if(!strcmp(c,"mem")) tprintf(t,"RAM usable: %lu MiB | kernel heap: %lu KiB used of %lu MiB\n",(unsigned long)(g_boot.mem_usable>>20),(unsigned long)(heap_used()>>10),(unsigned long)(heap_total()>>20));
    else if(!strcmp(c,"uname")) tprintf(t,"Losa %s x86_64\n",LOSA_VERSION);
    else if(!strcmp(c,"uptime")){ uint64_t s=timer_ticks()/TIMER_HZ; tprintf(t,"up %lu min %lu s\n",(unsigned long)(s/60),(unsigned long)(s%60)); }
    else if(!strcmp(c,"date")){ DateTime d; rtc_read(&d); tprintf(t,"%04d-%02d-%02d %02d:%02d:%02d\n",d.year,d.month,d.day,d.hour,d.min,d.sec); }
    else if(!strcmp(c,"lspci")){ for(int i=0;i<pci_count();i++){ const PciDev *d=pci_get(i); tprintf(t,"%02x:%02x.%x %04x:%04x %s\n",d->bus,d->slot,d->func,d->vendor,d->device,pci_class_name(d->cls,d->sub)); } }
    else if(!strcmp(c,"lsblk")){ if(!ata_count()) tputs(t,"no ATA disks\n"); for(int i=0;i<ata_count();i++){ AtaDisk *d=ata_get(i); tprintf(t,"disk%d  %lu MiB  %s\n",i,(unsigned long)(d->sectors/2048),d->model); } }
    else if(!strcmp(c,"dmesg")) tputs(t,klog_buffer());
    else if(!strcmp(c,"neofetch")) cmd_neofetch(t);
    else if(!strcmp(c,"theme")){ if(argc>1){ theme_set(katoi(argv[1])); settings_save(); } else tprintf(t,"theme 0-%d (current %d: %s)\n",THEME_COUNT-1,g_set.preset,theme_names[g_set.preset]); }
    else if(!strcmp(c,"apt")||!strcmp(c,"apt-get")) cmd_apt(t,argc,argv);
    else if(!strcmp(c,"update")) cmd_update(t,argc,argv);
    else if(!strcmp(c,"whoami")) tputs(t,"losa\n");
    else if(!strcmp(c,"hostname")) tputs(t,"losa\n");
    else if(!strcmp(c,"reboot")) power_reboot();
    else if(!strcmp(c,"shutdown")||!strcmp(c,"poweroff")) power_off();
    else tprintf(t,"%s: command not found (try 'help')\n",c);
}

static void t_draw(Window *w,int cx,int cy,int cw,int ch){
    Term *t=w->data; gfx_rect(cx,cy,cw,ch,RGB(16,18,24));
    char pr[160]; prompt_str(t,pr,sizeof pr);
    int rows=(ch-8)/CH, n=t->count+(t->col>0?1:0), start=n+1>rows?n+1-rows:0, y=cy+4;
    for(int i=start;i<n;i++,y+=CH) gfx_mono(cx+6,y,t->lines[i],RGB(200,230,200));
    char ln[300]; ksnprintf(ln,sizeof ln,"%s%s",pr,t->input);
    gfx_mono(cx+6,y,ln,RGB(120,220,140));
    if((timer_ticks()/50)&1) gfx_rect(cx+6+gfx_mono_w(ln),y+2,CW,CH-4,RGB(120,220,140));
}
static void t_key(Window *w,int k,int m){
    Term *t=w->data; (void)m;
    if(k=='\n'){
        char pr[160]; prompt_str(t,pr,sizeof pr); tprintf(t,"%s%s\n",pr,t->input);
        if(t->inlen){ if(t->nhist==16){ memmove(t->hist[0],t->hist[1],15*120); t->nhist--; } strlcpy_(t->hist[t->nhist++],t->input,120); }
        char line[120]; strlcpy_(line,t->input,sizeof line); t->inlen=0; t->input[0]=0; t->hpos=t->nhist;
        run(t,line);
    } else if(k=='\b'){ if(t->inlen) t->input[--t->inlen]=0; }
    else if(k==KEY_UP){ if(t->hpos>0){ t->hpos--; strlcpy_(t->input,t->hist[t->hpos],120); t->inlen=(int)strlen(t->input); } }
    else if(k==KEY_DOWN){ if(t->hpos<t->nhist-1){ t->hpos++; strlcpy_(t->input,t->hist[t->hpos],120); } else { t->hpos=t->nhist; t->input[0]=0; } t->inlen=(int)strlen(t->input); }
    else if(k>=32&&k<127&&t->inlen<110){ t->input[t->inlen++]=(char)k; t->input[t->inlen]=0; }
}
static void t_close(Window *w){ kfree(w->data); }
Window *app_terminal(void){
    Window *w=wm_create_i("terminal","Terminal",660,420); if(!w) return 0;
    Term *t=kzalloc(sizeof *t); strlcpy_(t->cwd,"/home/losa",sizeof t->cwd);
    tputs(t,"Losa OS terminal - type 'help' for commands.\n");
    w->data=t; w->draw=t_draw; w->on_key=t_key; w->on_close=t_close; return w;
}
