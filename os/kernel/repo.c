/* Losa OS - app repository (index.idk + .las files) and system updates (tar overlays) */
#include "repo.h"
#include "fs.h"

static char *trim(char *s){ while(*s==' '||*s=='\t') s++; char *e=s+strlen(s); while(e>s&&(e[-1]==' '||e[-1]=='\t'||e[-1]=='\r')) *--e=0; return s; }
static bool next_line(const char **pp,char *out,size_t sz){
    const char *p=*pp; if(!*p) return false; size_t i=0;
    while(*p&&*p!='\n'){ if(i+1<sz) out[i++]=*p; p++; } out[i]=0; if(*p=='\n') p++; *pp=p; return true;
}
int vercmp(const char *a,const char *b){
    if(*a=='v') a++; if(*b=='v') b++;
    for(;;){
        int x=0,y=0; while(*a>='0'&&*a<='9') x=x*10+(*a++-'0'); while(*b>='0'&&*b<='9') y=y*10+(*b++-'0');
        if(x!=y) return x>y?1:-1;
        if(*a=='.') a++; else if(*a&&!(*a>='0'&&*a<='9')) { while(*a&&*a!='.') a++; if(*a=='.') a++; }
        if(*b=='.') b++; else if(*b&&!(*b>='0'&&*b<='9')) { while(*b&&*b!='.') b++; if(*b=='.') b++; }
        if(!*a&&!*b) return 0;
    }
}

/* ---- repository ---- */
int repo_list(RepoApp *out,int max){
    const char *t=fs_text(REPO_DIR "/index.idk"); int n=0; char line[300], *f[6];
    if(!t) return 0;
    while(n<max && next_line(&t,line,sizeof line)){
        char *l=trim(line); if(!*l||*l=='#') continue;
        int k=0; f[k++]=l; for(char *p=l;*p&&k<6;p++) if(*p=='|'){ *p=0; f[k++]=p+1; }
        if(k<6) continue; for(int i=0;i<k;i++) f[i]=trim(f[i]);
        RepoApp *a=&out[n++]; memset(a,0,sizeof *a);
        strlcpy_(a->id,f[0],sizeof a->id); strlcpy_(a->name,f[1],sizeof a->name); strlcpy_(a->version,f[2],sizeof a->version);
        strlcpy_(a->category,f[3],sizeof a->category); strlcpy_(a->file,f[4],sizeof a->file); strlcpy_(a->desc,f[5],sizeof a->desc);
    }
    return n;
}
#define REG "/var/lib/losa/apps.installed"
bool repo_installed(const char *id,char *ver,size_t vsz){
    char path[64]; ksnprintf(path,sizeof path,APPS_DIR "/%s.las",id);
    if(!fs_find(path)) return false;
    if(ver&&vsz){ ver[0]=0; const char *t=fs_text(REG); char line[80];
        while(t&&next_line(&t,line,sizeof line)){ char *bar=strchr(line,'|'); if(!bar) continue; *bar=0; if(!strcmp(line,id)){ strlcpy_(ver,bar+1,vsz); break; } } }
    return true;
}
static void reg_set(const char *id,const char *ver){      /* ver==0 removes */
    const char *t=fs_text(REG); char *out=kzalloc((t?strlen(t):0)+80), line[80]; size_t o=0;
    while(t&&next_line(&t,line,sizeof line)){
        char copy[80]; strlcpy_(copy,line,sizeof copy); char *bar=strchr(copy,'|'); if(bar) *bar=0;
        if(!strcmp(copy,id)||!*trim(copy)) continue; size_t l=strlen(line); memcpy(out+o,line,l); o+=l; out[o++]='\n';
    }
    if(ver){ o+=(size_t)ksnprintf(out+o,70,"%s|%s\n",id,ver); }
    fs_write(REG,out,o); kfree(out);
}
static const RepoApp *find(RepoApp *list,int n,const char *id){ for(int i=0;i<n;i++) if(!strcmp(list[i].id,id)) return &list[i]; return 0; }
int repo_install(const char *id,char *msg,size_t msz){
    static RepoApp list[REPO_MAX]; int n=repo_list(list,REPO_MAX); const RepoApp *a=find(list,n,id);
    if(!a){ ksnprintf(msg,msz,"E: unable to locate app '%s' (try 'apt update' / 'apt search')",id); return -1; }
    char src[128],dst[64]; ksnprintf(src,sizeof src,REPO_DIR "/%s",a->file); ksnprintf(dst,sizeof dst,APPS_DIR "/%s.las",a->id);
    FsNode *f=fs_find(src); if(!f||f->dir){ ksnprintf(msg,msz,"E: package file %s is missing from the repository",a->file); return -1; }
    if(fs_write(dst,f->data?f->data:(uint8_t*)"",f->size)){ ksnprintf(msg,msz,"E: cannot write %s",dst); return -1; }
    reg_set(a->id,a->version); ksnprintf(msg,msz,"%s %s installed",a->name,a->version); return 0;
}
int repo_remove(const char *id,char *msg,size_t msz){
    char dst[64]; ksnprintf(dst,sizeof dst,APPS_DIR "/%s.las",id);
    if(!fs_find(dst)){ ksnprintf(msg,msz,"%s is not installed",id); return -1; }
    fs_remove(dst); reg_set(id,0); ksnprintf(msg,msz,"%s removed",id); return 0;
}
bool repo_has_update(const RepoApp *a){ char v[16]; return repo_installed(a->id,v,sizeof v) && vercmp(a->version,v)>0; }
int repo_upgrade_all(char *msg,size_t msz){
    static RepoApp list[REPO_MAX]; int n=repo_list(list,REPO_MAX), up=0; char m[100];
    for(int i=0;i<n;i++) if(repo_has_update(&list[i]) && repo_install(list[i].id,m,sizeof m)==0) up++;
    ksnprintf(msg,msz,up?"%d app(s) upgraded":"All apps are up to date",up); return up;
}
const char *repo_source_note(void){
    static char buf[110]; const char *t=fs_text(REPO_DIR "/SOURCE");
    if(!t){ strlcpy_(buf,"Repository: built-in starter apps (offline snapshot)",sizeof buf); return buf; }
    size_t i=0; while(t[i]&&t[i]!='\n'&&i<sizeof buf-1){ buf[i]=t[i]; i++; } buf[i]=0; return buf;
}

/* ---- system updates ---- */
const char *sys_version(void){
    static char v[16]; const char *t=fs_text("/etc/losa-version"); if(!t){ strlcpy_(v,LOSA_VERSION,sizeof v); return v; }
    size_t i=0; while(t[i]&&t[i]!='\n'&&t[i]!='\r'&&i<sizeof v-1){ v[i]=t[i]; i++; } v[i]=0; return v;
}
int sys_updates(SysUpdate *out,int max){
    FsNode *d=fs_find(UPDATES_DIR); int n=0; if(!d) return 0;
    for(FsNode *c=d->child;c&&n<max;c=c->next){
        size_t l=strlen(c->name); if(c->dir||strncmp(c->name,"losa-update-",12)||l<17||strcmp(c->name+l-4,".tar")) continue;
        char ver[16]; size_t vl=l-16; if(vl>15) vl=15; memcpy(ver,c->name+12,vl); ver[vl]=0;
        if(vercmp(ver,sys_version())<=0) continue;
        strlcpy_(out[n].file,c->name,sizeof out[n].file); strlcpy_(out[n].version,ver,sizeof out[n].version); n++;
    }
    for(int i=1;i<n;i++){ SysUpdate t=out[i]; int j=i-1; while(j>=0&&vercmp(out[j].version,t.version)>0){ out[j+1]=out[j]; j--; } out[j+1]=t; }
    return n;
}
int sys_apply(const char *file,char *msg,size_t msz){
    char path[128]; ksnprintf(path,sizeof path,UPDATES_DIR "/%s",file); FsNode *f=fs_find(path);
    if(!f||f->dir||!f->data){ ksnprintf(msg,msz,"update file not found"); return -1; }
    char ver[16]; size_t l=strlen(file),vl=l-16; if(vl>15) vl=15; memcpy(ver,file+12,vl); ver[vl]=0;
    uint8_t *copy=kmalloc(f->size+1); if(!copy){ ksnprintf(msg,msz,"out of memory"); return -1; }
    memcpy(copy,f->data,f->size); size_t n=fs_load_tar(copy,f->size); kfree(copy);
    fs_write("/etc/losa-version",ver,strlen(ver)); fs_remove(path);
    ksnprintf(msg,msz,"Applied %lu file(s), now version %s. Kernel (boot/) changes need a new ISO.",(unsigned long)n,ver); return 0;
}
