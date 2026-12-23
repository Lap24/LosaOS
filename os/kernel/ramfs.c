/* Losa OS - in-memory file system, populated from the initrd tar */
#include "fs.h"

static FsNode root;
static size_t nfiles;
FsNode *fs_root(void){ if(!root.name[0]){ root.name[0]='/'; root.dir=true; } return &root; }

static FsNode *child_named(FsNode *d, const char *name, size_t len){
    for(FsNode *c=d->child;c;c=c->next) if(strlen(c->name)==len && !memcmp(c->name,name,len)) return c;
    return 0;
}
static FsNode *add_child(FsNode *d, const char *name, size_t len, bool dir){
    FsNode *n=kzalloc(sizeof *n); if(!n) return 0;
    if(len>sizeof n->name-1) len=sizeof n->name-1;
    memcpy(n->name,name,len); n->dir=dir; n->parent=d;
    FsNode **pp=&d->child; while(*pp) pp=&(*pp)->next; *pp=n;
    if(!dir) nfiles++;
    return n;
}
FsNode *fs_find(const char *p){
    FsNode *n=fs_root();
    while(*p){
        while(*p=='/') p++;
        if(!*p) break;
        const char *e=p; while(*e&&*e!='/') e++;
        n=child_named(n,p,(size_t)(e-p)); if(!n||(!n->dir&&*e=='/')) return 0;
        p=e;
    }
    return n;
}
FsNode *fs_create(const char *p, bool dir){
    FsNode *n=fs_root();
    while(*p){
        while(*p=='/') p++;
        if(!*p) break;
        const char *e=p; while(*e&&*e!='/') e++;
        FsNode *c=child_named(n,p,(size_t)(e-p));
        bool last=(*e==0)||(e[1]==0&&*e=='/');
        if(!c) c=add_child(n,p,(size_t)(e-p),last?dir:true);
        if(!c) return 0;
        n=c; p=e;
    }
    return n;
}
static int grow(FsNode *n, size_t need){
    if(n->data && need<=n->cap) return 0;
    size_t nc=n->cap?n->cap:256; while(nc<need) nc*=2;
    uint8_t *nd=kmalloc(nc+1); if(!nd) return -1;
    if(n->data){ memcpy(nd,n->data,n->size); kfree(n->data); }
    n->data=nd; n->cap=nc; return 0;
}
int fs_write(const char *p, const void *d, size_t len){
    FsNode *n=fs_create(p,false); if(!n||n->dir) return -1;
    n->size=0; if(grow(n,len)) return -1;
    if(len) memcpy(n->data,d,len);
    n->size=len; n->data[len]=0; return 0;
}
int fs_append(const char *p, const void *d, size_t len){
    FsNode *n=fs_create(p,false); if(!n||n->dir) return -1;
    if(grow(n,n->size+len)) return -1;
    memcpy(n->data+n->size,d,len); n->size+=len; n->data[n->size]=0; return 0;
}
int fs_remove(const char *p){
    FsNode *n=fs_find(p); if(!n||n==&root||n->child) return -1;
    FsNode **pp=&n->parent->child; while(*pp!=n) pp=&(*pp)->next; *pp=n->next;
    if(!n->dir) nfiles--;
    kfree(n->data); kfree(n); return 0;
}
static bool name_taken(FsNode *dir,const char *name,FsNode *except){ for(FsNode *c=dir->child;c;c=c->next) if(c!=except&&!strcmp(c->name,name)) return true; return false; }
int fs_rename(const char *path,const char *newname){
    FsNode *n=fs_find(path); if(!n||n==&root||!newname[0]||strchr(newname,'/')||strlen(newname)>=sizeof n->name) return -1;
    if(name_taken(n->parent,newname,n)) return -1; strlcpy_(n->name,newname,sizeof n->name); return 0;
}
int fs_move(const char *src,const char *dst){
    FsNode *n=fs_find(src); if(!n||n==&root) return -1; FsNode *d=fs_find(dst); FsNode *np; char nm[48];
    strlcpy_(nm,n->name,sizeof nm);
    if(d&&d->dir) np=d;
    else { char pp[128]; strlcpy_(pp,dst,sizeof pp); size_t l=strlen(pp); while(l>1&&pp[l-1]=='/') pp[--l]=0; size_t k=l; while(k>0&&pp[k-1]!='/') k--;
        strlcpy_(nm,pp+k,sizeof nm); if(k>1) pp[k-1]=0; else pp[1]=0; np=fs_find(k?pp:"/"); if(!np||!np->dir||!nm[0]) return -1; }
    for(FsNode *a=np;a;a=a->parent) if(a==n) return -1;              /* not into itself */
    if(name_taken(np,nm,n)) return -1;
    FsNode **pp2=&n->parent->child; while(*pp2!=n) pp2=&(*pp2)->next; *pp2=n->next; n->next=0;
    FsNode **t=&np->child; while(*t) t=&(*t)->next; *t=n; n->parent=np; strlcpy_(n->name,nm,sizeof n->name); return 0;
}
void fs_normalize(const char *cwd, const char *path, char *out, size_t outsz){
    char tmp[256]; tmp[0]=0;
    if(path[0]!='/'){ strlcpy_(tmp,cwd,sizeof tmp); size_t l=strlen(tmp); if(l&&tmp[l-1]!='/') strlcpy_(tmp+l,"/",sizeof tmp-l); }
    size_t l=strlen(tmp); strlcpy_(tmp+l,path,sizeof tmp-l);
    char res[256]; size_t rl=0; res[0]=0;
    const char *p=tmp;
    while(*p){
        while(*p=='/') p++;
        if(!*p) break;
        const char *e=p; while(*e&&*e!='/') e++;
        size_t sl=(size_t)(e-p);
        if(sl==1&&p[0]=='.'){}
        else if(sl==2&&p[0]=='.'&&p[1]=='.'){ while(rl&&res[rl-1]!='/') rl--; if(rl) rl--; res[rl]=0; }
        else if(rl+sl+2<sizeof res){ res[rl++]='/'; memcpy(res+rl,p,sl); rl+=sl; res[rl]=0; }
        p=e;
    }
    if(!rl){ res[0]='/'; res[1]=0; }
    strlcpy_(out,res,outsz);
}
void fs_path_of(FsNode *n, char *out, size_t outsz){
    if(!n->parent){ strlcpy_(out,"/",outsz); return; }
    char tmp[256]; fs_path_of(n->parent,tmp,sizeof tmp);
    size_t l=strlen(tmp); if(l>1) strlcpy_(tmp+l,"/",sizeof tmp-l);
    l=strlen(tmp); strlcpy_(tmp+l,n->name,sizeof tmp-l);
    strlcpy_(out,tmp,outsz);
}
static size_t octal(const char *s, int n){ size_t v=0; for(int i=0;i<n&&s[i]>='0'&&s[i]<='7';i++) v=v*8+(s[i]-'0'); return v; }
size_t fs_load_tar(const void *tar, size_t size){
    const uint8_t *p=tar, *end=p+size; size_t count=0;
    while(p+512<=end && p[0]){
        char name[256]; size_t fsz=octal((const char*)p+124,12); char type=(char)p[156];
        char pre[156]; strncpy(pre,(const char*)p+345,155); pre[155]=0;
        char nm[101]; strncpy(nm,(const char*)p,100); nm[100]=0;
        if(pre[0]) ksnprintf(name,sizeof name,"%s/%s",pre,nm); else strlcpy_(name,nm,sizeof name);
        const char *q=name; while(q[0]=='.'&&q[1]=='/') q+=2;
        if(type=='5') fs_create(q,true);
        else if(type=='0'||type==0){ fs_write(q,p+512,fsz); count++; }
        p+=512+((fsz+511)&~511ull);
    }
    return count;
}
size_t fs_total_files(void){ return nfiles; }
const char *fs_text(const char *p){ FsNode *n=fs_find(p); return (n&&!n->dir&&n->data)?(const char*)n->data:0; }
