/* Losa OS - .idk package list parser
 * Line formats:
 *   # comment
 *   @repo <name> | <url>
 *   <name> | <version> | <category> | <flags> | <source> | <description>
 */
#include "pkg.h"
#include "fs.h"

static char *trim(char *s){ while(*s==' '||*s=='\t') s++; char *e=s+strlen(s); while(e>s&&(e[-1]==' '||e[-1]=='\t'||e[-1]=='\r')) *--e=0; return s; }
static int split(char *line, char **f, int max){
    int n=0; f[n++]=line;
    for(char *p=line;*p&&n<max;p++) if(*p=='|'){ *p=0; f[n++]=p+1; }
    for(int i=0;i<n;i++) f[i]=trim(f[i]);
    return n;
}
static bool next_line(const char **pp, char *out, size_t sz){
    const char *p=*pp; if(!*p) return false;
    size_t i=0; while(*p&&*p!='\n'){ if(i+1<sz) out[i++]=*p; p++; }
    out[i]=0; if(*p=='\n') p++; *pp=p; return true;
}
int pkg_load(const char *path, Package *out, int max){
    const char *t=fs_text(path); int n=0; char line[256], *f[8];
    if(!t) return 0;
    while(n<max && next_line(&t,line,sizeof line)){
        char *l=trim(line); if(!*l||*l=='#'||*l=='@') continue;
        if(split(l,f,6)<6) continue;
        Package *p=&out[n++]; memset(p,0,sizeof *p);
        strlcpy_(p->name,f[0],sizeof p->name); strlcpy_(p->version,f[1],sizeof p->version);
        strlcpy_(p->category,f[2],sizeof p->category); strlcpy_(p->flags,f[3],sizeof p->flags);
        strlcpy_(p->source,f[4],sizeof p->source); strlcpy_(p->desc,f[5],sizeof p->desc);
        p->required=!strcmp(p->flags,"required"); p->is_default=p->required||!strcmp(p->flags,"default");
    }
    return n;
}
int pkg_repos(const char *path, PkgRepo *out, int max){
    const char *t=fs_text(path); int n=0; char line[256], *f[3];
    if(!t) return 0;
    while(n<max && next_line(&t,line,sizeof line)){
        if(strncmp(line,"@repo",5)) continue;
        if(split(line+5,f,2)<2) continue;
        strlcpy_(out[n].name,f[0],sizeof out[n].name); strlcpy_(out[n].url,f[1],sizeof out[n].url); n++;
    }
    return n;
}
bool pkg_in_list(const char *path, const char *name){
    const char *t=fs_text(path); char line[96];
    while(t && next_line(&t,line,sizeof line)) if(!strcmp(trim(line),name)) return true;
    return false;
}
void pkg_list_add(const char *path, const char *name){
    if(pkg_in_list(path,name)) return;
    fs_append(path,name,strlen(name)); fs_append(path,"\n",1);
}
void pkg_list_remove(const char *path, const char *name){
    const char *t=fs_text(path); if(!t) return;
    char *out=kzalloc(strlen(t)+1), line[96]; size_t o=0;
    while(next_line(&t,line,sizeof line)){
        char *l=trim(line); if(!*l||!strcmp(l,name)) continue;
        size_t k=strlen(l); memcpy(out+o,l,k); o+=k; out[o++]='\n';
    }
    fs_write(path,out,o); kfree(out);
}
