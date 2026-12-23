/* Losa OS - LosaScript (.las) interpreter: lets downloadable apps run safely inside a window.
 *
 *   # name: Hello          <- header comments (name, id, version, category, description)
 *   window "Hello" 360 200
 *   label  msg 20 20 "Hello!"
 *   input  box 20 60 200 "type here"
 *   button go  20 100 120 30 "Click" on_go
 *   canvas pad 20 140 200 100 on_draw
 *   on_go:
 *       n = n + 1
 *       set msg "Clicked " + n + " times: " + text(box)
 *
 * Statements: x = expr | set id expr | if/else/end | while/end | call h | return | exit | msgbox expr
 *             plot c x y col | line c x1 y1 x2 y2 col | fillrect c x y w h col | clear c col
 *             circle c x y r col | save key expr | toast expr | title expr
 * Declarations: window label button input canvas rect timer onkey checkbox slider progress
 * Functions: text(id) value(id) checked(id) load(key) len(s) str(n) num(s) mid(s,start,len) chr(n) rnd(n) ticks()
 *            hour() minute() second() day() month() year() sin(deg) cos(deg) abs(n) min(a,b) max(a,b)
 * Event variables: mx my btn (canvas)  key (onkey)
 */
#include "ui.h"
#include "fs.h"

#define MAXL 600
#define MAXW 48
#define MAXV 48
#define MAXH 40
#define STEP_LIMIT 300000
typedef struct { bool str; long long n; char s[96]; } Val;
typedef struct { char name[20]; Val v; } Var;
enum { W_LABEL=1, W_BUTTON, W_INPUT, W_CANVAS, W_RECT, W_CHECK, W_SLIDER, W_PROGRESS };
typedef struct { int t; char id[20], hname[20]; int x,y,w,h; char text[96]; uint32_t color; uint32_t *px; int val, mn, mx; } Widget;
typedef struct {
    char *src; char *line[MAXL]; int nl; int match[MAXL];
    struct { char name[20]; int line; } hd[MAXH]; int nh;
    Var var[MAXV]; int nv; Widget wd[MAXW]; int nw; int focus, cap;
    char onkey[20], ontimer[20]; int timer_ms; uint64_t last_timer;
    char title[48], name[32]; int ww, wh; long steps; bool dead; char err[90]; int depth; Window *win;
} Script;

static bool idc(char c){ return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'; }
static void ws(const char **p){ while(**p==' '||**p=='\t') (*p)++; }
static bool kw(const char *p,const char *w){ size_t l=strlen(w); return !strncmp(p,w,l)&&!idc(p[l]); }
static void fail(Script *s,const char *m){ if(!s->dead){ s->dead=true; strlcpy_(s->err,m,sizeof s->err); } }
static Val vn(long long n){ Val v; v.str=false; v.n=n; v.s[0]=0; return v; }
static Val vs(const char *t){ Val v; v.str=true; v.n=0; strlcpy_(v.s,t,sizeof v.s); return v; }
static void tostr(const Val *v,char *o,size_t n){ if(v->str) strlcpy_(o,v->s,n); else ksnprintf(o,n,"%lld",v->n); }
static long long tonum(const Val *v){ return v->str ? katoi(v->s) : v->n; }
static Var *getvar(Script *s,const char *name,bool create){
    for(int i=0;i<s->nv;i++) if(!strcmp(s->var[i].name,name)) return &s->var[i];
    if(!create||s->nv>=MAXV){ if(create) fail(s,"too many variables"); return 0; }
    Var *v=&s->var[s->nv++]; strlcpy_(v->name,name,sizeof v->name); v->v=vn(0); return v;
}
static Widget *getw(Script *s,const char *id){ for(int i=0;i<s->nw;i++) if(!strcmp(s->wd[i].id,id)) return &s->wd[i]; return 0; }
static void kv_path(Script *s,char *o,size_t n){ char nm[32]; int k=0; for(const char *c=s->name;*c&&k<30;c++){ char ch=*c; if(ch>='A'&&ch<='Z') ch+=32; if((ch>='a'&&ch<='z')||(ch>='0'&&ch<='9')) nm[k++]=ch; } nm[k]=0; if(!k) strlcpy_(nm,"app",sizeof nm); ksnprintf(o,n,"/var/lib/losa/appdata/%s.conf",nm); }
static void kv_get(Script *s,const char *key,char *out,size_t on){
    char path[80]; kv_path(s,path,sizeof path); const char *t=fs_text(path); out[0]=0; size_t kl=strlen(key);
    while(t&&*t){ if(!strncmp(t,key,kl)&&t[kl]=='='){ size_t i=0; const char *v=t+kl+1; while(*v&&*v!='\n'&&i+1<on) out[i++]=*v++; out[i]=0; return; } while(*t&&*t!='\n') t++; if(*t) t++; }
}
static void kv_set(Script *s,const char *key,const char *val){
    char path[80]; kv_path(s,path,sizeof path); const char *t=fs_text(path); size_t cap=(t?strlen(t):0)+strlen(key)+strlen(val)+8; char *o=kzalloc(cap); size_t n=0, kl=strlen(key);
    while(t&&*t){ const char *e=t; while(*e&&*e!='\n') e++; size_t l=(size_t)(e-t); if(!(l>kl&&!strncmp(t,key,kl)&&t[kl]=='=')){ memcpy(o+n,t,l); n+=l; o[n++]='\n'; } t=*e?e+1:e; }
    n+=(size_t)ksnprintf(o+n,cap-n,"%s=%s\n",key,val); fs_write(path,o,n); kfree(o);
}
static int ident(const char **p,char *o,size_t n){ ws(p); size_t i=0; while(idc(**p)){ if(i+1<n) o[i++]=**p; (*p)++; } o[i]=0; return (int)i; }

static Val e_or(Script *s,const char **p);
static Val e_prim(Script *s,const char **p){
    ws(p); const char *q=*p;
    if(*q=='('){ (*p)++; Val v=e_or(s,p); ws(p); if(**p==')') (*p)++; else fail(s,"missing )"); return v; }
    if(*q=='"'){ char b[96]; int i=0; q++; while(*q&&*q!='"'){ if(i<95) b[i++]=*q; q++; } b[i]=0; if(*q=='"') q++; *p=q; return vs(b); }
    if(*q>='0'&&*q<='9'){
        long long n=0; if(q[0]=='0'&&(q[1]=='x'||q[1]=='X')){ q+=2; while((*q>='0'&&*q<='9')||(*q>='a'&&*q<='f')||(*q>='A'&&*q<='F')){ int d=*q<='9'?*q-'0':(*q|32)-'a'+10; n=n*16+d; q++; } }
        else while(*q>='0'&&*q<='9') n=n*10+(*q++-'0');
        *p=q; return vn(n);
    }
    if(idc(*q)){
        char id[20]; ident(p,id,sizeof id);
        if(**p=='('){
            (*p)++; Val a=vn(0),b=vn(0),c=vn(0); char wid[20]; wid[0]=0;
            if(!strcmp(id,"text")||!strcmp(id,"value")||!strcmp(id,"checked")){ ident(p,wid,sizeof wid); }
            else if(!strcmp(id,"load")){ ws(p); if(**p=='"'){ char kb[40]; int i=0; (*p)++; while(**p&&**p!='"'){ if(i<39) kb[i++]=**p; (*p)++; } kb[i]=0; if(**p=='"') (*p)++; strlcpy_(wid,kb,sizeof wid); } else ident(p,wid,sizeof wid); }
            else { ws(p); if(**p!=')'){ a=e_or(s,p); ws(p); if(**p==','){ (*p)++; b=e_or(s,p); ws(p); if(**p==','){ (*p)++; c=e_or(s,p); } } } }
            ws(p); if(**p==')') (*p)++; else fail(s,"missing ) in call");
            if(!strcmp(id,"text")){ Widget *w=getw(s,wid); return w?vs(w->text):vs(""); }
            if(!strcmp(id,"value")||!strcmp(id,"checked")){ Widget *w=getw(s,wid); return vn(w?w->val:0); }
            if(!strcmp(id,"load")){ char o[96]; kv_get(s,wid,o,sizeof o); return vs(o); }
            if(!strcmp(id,"hour")||!strcmp(id,"minute")||!strcmp(id,"second")||!strcmp(id,"day")||!strcmp(id,"month")||!strcmp(id,"year")){
                DateTime d; rtc_read(&d); return vn(id[0]=='h'?d.hour:id[0]=='d'?d.day:id[0]=='y'?d.year:!strcmp(id,"minute")?d.min:!strcmp(id,"second")?d.sec:d.month); }
            if(!strcmp(id,"sin")) return vn(isin((int)tonum(&a)));
            if(!strcmp(id,"cos")) return vn(icos((int)tonum(&a)));
            if(!strcmp(id,"abs")){ long long x=tonum(&a); return vn(x<0?-x:x); }
            if(!strcmp(id,"min")){ long long x=tonum(&a),y=tonum(&b); return vn(x<y?x:y); }
            if(!strcmp(id,"max")){ long long x=tonum(&a),y=tonum(&b); return vn(x>y?x:y); }
            if(!strcmp(id,"len")){ char t[96]; tostr(&a,t,sizeof t); return vn((long long)strlen(t)); }
            if(!strcmp(id,"str")){ char t[96]; tostr(&a,t,sizeof t); return vs(t); }
            if(!strcmp(id,"num")) return vn(tonum(&a));
            if(!strcmp(id,"chr")){ char t[2]={ (char)tonum(&a),0 }; return vs(t); }
            if(!strcmp(id,"rnd")){ long long m=tonum(&a); return vn(m>0?(long long)(krand()%(uint32_t)m):0); }
            if(!strcmp(id,"ticks")) return vn((long long)timer_ticks());
            if(!strcmp(id,"mid")){ char t[96],o[96]; tostr(&a,t,sizeof t); long long st=tonum(&b), n=tonum(&c), l=(long long)strlen(t); if(st<0) st=0; if(st>l) st=l; if(n<0) n=0; if(st+n>l) n=l-st; memcpy(o,t+st,(size_t)n); o[n]=0; return vs(o); }
            fail(s,"unknown function"); return vn(0);
        }
        Var *v=getvar(s,id,false); return v?v->v:vn(0);
    }
    fail(s,"bad expression"); return vn(0);
}
static Val e_un(Script *s,const char **p){ ws(p); if(**p=='-'){ (*p)++; Val v=e_un(s,p); return vn(-tonum(&v)); } return e_prim(s,p); }
static Val e_mul(Script *s,const char **p){
    Val a=e_un(s,p);
    for(;;){ ws(p); char o=**p; if(o!='*'&&o!='/'&&o!='%') return a; (*p)++; Val b=e_un(s,p); long long x=tonum(&a), y=tonum(&b);
        if(o=='*') a=vn(x*y); else if(!y){ fail(s,"division by zero"); a=vn(0); } else a=vn(o=='/'?x/y:x%y); }
}
static Val e_add(Script *s,const char **p){
    Val a=e_mul(s,p);
    for(;;){ ws(p); char o=**p; if(o!='+'&&o!='-') return a; (*p)++; Val b=e_mul(s,p);
        if(o=='+'&&(a.str||b.str)){ char x[96],y[96]; tostr(&a,x,sizeof x); tostr(&b,y,sizeof y); size_t l=strlen(x); strlcpy_(x+l,y,sizeof x-l); a=vs(x); }
        else a=vn(o=='+'?tonum(&a)+tonum(&b):tonum(&a)-tonum(&b)); }
}
static Val e_cmp(Script *s,const char **p){
    Val a=e_add(s,p); ws(p); const char *q=*p; int op=0;
    if(!strncmp(q,"==",2)){ op=1; *p+=2; } else if(!strncmp(q,"!=",2)){ op=2; *p+=2; } else if(!strncmp(q,"<=",2)){ op=5; *p+=2; }
    else if(!strncmp(q,">=",2)){ op=6; *p+=2; } else if(*q=='<'){ op=3; (*p)++; } else if(*q=='>'){ op=4; (*p)++; } else return a;
    Val b=e_add(s,p); int c;
    if(a.str&&b.str) c=strcmp(a.s,b.s); else { long long x=tonum(&a), y=tonum(&b); c=x<y?-1:x>y?1:0; }
    switch(op){ case 1: return vn(c==0); case 2: return vn(c!=0); case 3: return vn(c<0); case 4: return vn(c>0); case 5: return vn(c<=0); default: return vn(c>=0); }
}
static Val e_not(Script *s,const char **p){ ws(p); if(kw(*p,"not")){ *p+=3; Val v=e_not(s,p); return vn(!tonum(&v)); } return e_cmp(s,p); }
static Val e_and(Script *s,const char **p){ Val a=e_not(s,p); for(;;){ ws(p); if(!kw(*p,"and")) return a; *p+=3; Val b=e_not(s,p); a=vn(tonum(&a)&&tonum(&b)); } }
static Val e_or(Script *s,const char **p){ Val a=e_and(s,p); for(;;){ ws(p); if(!kw(*p,"or")) return a; *p+=2; Val b=e_and(s,p); a=vn(tonum(&a)||tonum(&b)); } }

/* ---------- statements ---------- */
static bool is_label(const char *l){ const char *p=l; if(!idc(*p)) return false; while(idc(*p)) p++; return p[0]==':'&&p[1]==0; }
static int find_handler(Script *s,const char *name){ for(int i=0;i<s->nh;i++) if(!strcmp(s->hd[i].name,name)) return s->hd[i].line; return -1; }
static bool token(const char **p,char *o,size_t n,bool *quoted){
    ws(p); if(!**p) return false; size_t i=0; if(quoted) *quoted=false;
    if(**p=='"'){ (*p)++; while(**p&&**p!='"'){ if(i+1<n) o[i++]=**p; (*p)++; } if(**p=='"') (*p)++; if(quoted) *quoted=true; }
    else while(**p&&**p!=' '&&**p!='\t'){ if(i+1<n) o[i++]=**p; (*p)++; }
    o[i]=0; return true;
}
static long long targ(Script *s,const char **p){ char t[48]; if(!token(p,t,sizeof t,0)){ fail(s,"missing argument"); return 0; } const char *q=t; Val v=e_or(s,&q); return tonum(&v); }
static void run_handler(Script *s,int line);
static int skip_to(Script *s,int pc){ return s->match[pc]; }
static int exec(Script *s,int pc){
    if(s->dead) return -1;
    if(++s->steps>STEP_LIMIT){ fail(s,"script ran too long"); return -1; }
    const char *p=s->line[pc];
    if(kw(p,"if")){ p+=2; Val c=e_or(s,&p); if(tonum(&c)) return pc+1; return skip_to(s,pc)+1; }
    if(kw(p,"else")) return skip_to(s,pc)+1;
    if(kw(p,"while")){ p+=5; Val c=e_or(s,&p); if(tonum(&c)) return pc+1; return skip_to(s,pc)+1; }
    if(kw(p,"end")){ int m=s->match[pc]; return m>=0 ? m : pc+1; }
    if(kw(p,"return")) return -1;
    if(kw(p,"exit")){ if(s->win) wm_close(s->win); return -1; }
    if(kw(p,"call")){ p+=4; char h[20]; ident(&p,h,sizeof h); int l=find_handler(s,h); if(l<0) fail(s,"unknown handler"); else if(s->depth<8) run_handler(s,l+1); return pc+1; }
    if(kw(p,"set")){ p+=3; char id[20]; ident(&p,id,sizeof id); Widget *w=getw(s,id); Val v=e_or(s,&p);
        if(!w) fail(s,"unknown widget"); else if(w->t==W_CHECK||w->t==W_SLIDER||w->t==W_PROGRESS){ w->val=(int)tonum(&v); if(w->t!=W_CHECK){ if(w->val<w->mn) w->val=w->mn; if(w->val>w->mx) w->val=w->mx; } } else tostr(&v,w->text,sizeof w->text);
        wm_dirty(); return pc+1; }
    if(kw(p,"save")){ p+=4; char k[40]; bool q; token(&p,k,sizeof k,&q); Val v=e_or(s,&p); char t[96]; tostr(&v,t,sizeof t); kv_set(s,k,t); return pc+1; }
    if(kw(p,"toast")){ p+=5; Val v=e_or(s,&p); char t[96]; tostr(&v,t,sizeof t); wm_toast(t); return pc+1; }
    if(kw(p,"title")){ p+=5; Val v=e_or(s,&p); if(s->win){ tostr(&v,s->win->title,sizeof s->win->title); } return pc+1; }
    if(kw(p,"msgbox")){ p+=6; Val v=e_or(s,&p); char t[96]; tostr(&v,t,sizeof t); wm_msgbox(s->name[0]?s->name:"App",t); return pc+1; }
    if(kw(p,"plot")||kw(p,"line")||kw(p,"fillrect")||kw(p,"clear")||kw(p,"circle")){
        char cmd[12]; ident(&p,cmd,sizeof cmd); char cid[20]; ident(&p,cid,sizeof cid); Widget *w=getw(s,cid);
        if(!w||w->t!=W_CANVAS){ fail(s,"not a canvas"); return -1; }
        if(!strcmp(cmd,"circle")){ long long cx=targ(s,&p),cy=targ(s,&p),r=targ(s,&p); uint32_t c=(uint32_t)targ(s,&p); if(r>300) r=300;
            for(long long j=-r;j<=r;j++) for(long long i=-r;i<=r;i++) if(i*i+j*j<=r*r){ long long X=cx+i,Y=cy+j; if(X>=0&&Y>=0&&X<w->w&&Y<w->h) w->px[Y*w->w+X]=c; } }
        else if(!strcmp(cmd,"clear")){ uint32_t c=(uint32_t)targ(s,&p); for(int i=0;i<w->w*w->h;i++) w->px[i]=c; }
        else if(!strcmp(cmd,"plot")){ long long x=targ(s,&p),y=targ(s,&p); uint32_t c=(uint32_t)targ(s,&p); if(x>=0&&y>=0&&x<w->w&&y<w->h) w->px[y*w->w+x]=c; }
        else if(!strcmp(cmd,"fillrect")){ long long x=targ(s,&p),y=targ(s,&p),ww=targ(s,&p),hh=targ(s,&p); uint32_t c=(uint32_t)targ(s,&p);
            for(long long j=y;j<y+hh;j++) for(long long i=x;i<x+ww;i++) if(i>=0&&j>=0&&i<w->w&&j<w->h) w->px[j*w->w+i]=c; }
        else { long long x0=targ(s,&p),y0=targ(s,&p),x1=targ(s,&p),y1=targ(s,&p); uint32_t c=(uint32_t)targ(s,&p);
            long long dx=x1>x0?x1-x0:x0-x1, dy=y1>y0?y0-y1:y1-y0, sx=x0<x1?1:-1, sy=y0<y1?1:-1, er=dx+dy; int guard=0;
            for(;guard<4000;guard++){ if(x0>=0&&y0>=0&&x0<w->w&&y0<w->h) w->px[y0*w->w+x0]=c; if(x0==x1&&y0==y1) break; long long e2=2*er; if(e2>=dy){ er+=dy; x0+=sx; } if(e2<=dx){ er+=dx; y0+=sy; } } }
        wm_dirty(); return pc+1;
    }
    /* assignment: name = expr */
    char id[20]; const char *q=p; if(ident(&q,id,sizeof id)){ ws(&q); if(*q=='='&&q[1]!='='){ q++; Val v=e_or(s,&q); Var *var=getvar(s,id,true); if(var) var->v=v; return pc+1; } }
    char m[90]; ksnprintf(m,sizeof m,"line %d: cannot understand '%s'",pc+1,s->line[pc]); fail(s,m); return -1;
}
static void run_handler(Script *s,int line){
    if(line<0||s->dead) return; s->depth++; int pc=line;
    while(pc>=0&&pc<s->nl&&!is_label(s->line[pc])) pc=exec(s,pc);
    s->depth--;
}
static void call_named(Script *s,const char *name){ if(!name[0]) return; int l=find_handler(s,name); if(l>=0){ s->steps=0; run_handler(s,l+1); } }
static void setv(Script *s,const char *n,long long v){ Var *x=getvar(s,n,true); if(x) x->v=vn(v); }

/* ---------- declarations ---------- */
static bool declare(Script *s,const char *p){
    char t[96]; bool q;
    if(kw(p,"window")){ p+=6; token(&p,t,sizeof t,&q); strlcpy_(s->title,t,sizeof s->title); s->ww=(int)targ(s,&p); s->wh=(int)targ(s,&p); return true; }
    if(kw(p,"timer")){ p+=5; s->timer_ms=(int)targ(s,&p); token(&p,s->ontimer,sizeof s->ontimer,0); return true; }
    if(kw(p,"onkey")){ p+=5; token(&p,s->onkey,sizeof s->onkey,0); return true; }
    int type=0; if(kw(p,"label")){ type=W_LABEL; p+=5; } else if(kw(p,"button")){ type=W_BUTTON; p+=6; } else if(kw(p,"input")){ type=W_INPUT; p+=5; }
    else if(kw(p,"canvas")){ type=W_CANVAS; p+=6; } else if(kw(p,"checkbox")){ type=W_CHECK; p+=8; } else if(kw(p,"slider")){ type=W_SLIDER; p+=6; } else if(kw(p,"progress")){ type=W_PROGRESS; p+=8; } else if(kw(p,"rect")){ type=W_RECT; p+=4; }
    if(!type) return false;
    if(s->nw>=MAXW){ fail(s,"too many widgets"); return true; }
    Widget *w=&s->wd[s->nw++]; memset(w,0,sizeof *w); w->t=type;
    if(type==W_RECT){ w->x=(int)targ(s,&p); w->y=(int)targ(s,&p); w->w=(int)targ(s,&p); w->h=(int)targ(s,&p); w->color=(uint32_t)targ(s,&p); return true; }
    token(&p,w->id,sizeof w->id,0); w->x=(int)targ(s,&p); w->y=(int)targ(s,&p);
    if(type==W_LABEL){ token(&p,t,sizeof t,&q); strlcpy_(w->text,t,sizeof w->text); }
    else if(type==W_BUTTON){ w->w=(int)targ(s,&p); w->h=(int)targ(s,&p); token(&p,t,sizeof t,&q); strlcpy_(w->text,t,sizeof w->text); token(&p,w->hname,sizeof w->hname,0); }
    else if(type==W_INPUT){ w->w=(int)targ(s,&p); w->h=26; token(&p,t,sizeof t,&q); strlcpy_(w->text,t,sizeof w->text); token(&p,w->hname,sizeof w->hname,0); }
    else if(type==W_CHECK){ token(&p,t,sizeof t,&q); strlcpy_(w->text,t,sizeof w->text); token(&p,w->hname,sizeof w->hname,0); w->w=200; w->h=20; }
    else if(type==W_SLIDER){ w->w=(int)targ(s,&p); w->mn=(int)targ(s,&p); w->mx=(int)targ(s,&p); w->val=w->mn; w->h=22; token(&p,w->hname,sizeof w->hname,0); }
    else if(type==W_PROGRESS){ w->w=(int)targ(s,&p); w->h=(int)targ(s,&p); w->mn=0; w->mx=100; }
    else { w->w=(int)targ(s,&p); w->h=(int)targ(s,&p); token(&p,w->hname,sizeof w->hname,0);
        if(w->w<1||w->h<1||w->w*w->h>480*400){ fail(s,"canvas too large"); return true; }
        w->px=kmalloc((size_t)w->w*w->h*4); if(!w->px){ fail(s,"out of memory"); return true; } for(int i=0;i<w->w*w->h;i++) w->px[i]=0xFFFFFF; }
    return true;
}
static void load(Script *s){
    char *p=s->src;
    while(*p){
        char *e=p; while(*e&&*e!='\n') e++; char *next=*e?e+1:e; *e=0;
        while(*p==' '||*p=='\t') p++; char *t=p+strlen(p); while(t>p&&(t[-1]==' '||t[-1]=='\t'||t[-1]=='\r')) *--t=0;
        if(*p&&*p!='#'){ if(s->nl>=MAXL){ fail(s,"script too long"); return; } s->line[s->nl++]=p; }
        p=next;
    }
    int st[64], sp=0;
    for(int i=0;i<s->nl;i++){
        const char *l=s->line[i]; s->match[i]=-1;
        if(is_label(l)){ if(s->nh<MAXH){ size_t n=strlen(l)-1; if(n>19) n=19; memcpy(s->hd[s->nh].name,l,n); s->hd[s->nh].name[n]=0; s->hd[s->nh].line=i; s->nh++; } }
        else if(kw(l,"if")||kw(l,"while")){ if(sp>=64){ fail(s,"blocks nested too deeply"); return; } st[sp++]=i; }
        else if(kw(l,"else")){ if(!sp){ fail(s,"else without if"); return; } int j=st[--sp]; s->match[j]=i; st[sp++]=i; }
        else if(kw(l,"end")){ if(!sp){ fail(s,"end without if/while"); return; } int j=st[--sp];
            if(kw(s->line[j],"while")){ s->match[j]=i; s->match[i]=j; } else { s->match[j]=i; s->match[i]=-1; } }
    }
    if(sp) fail(s,"missing end");
}
static void check(Script *s){ if(s->dead && s->err[0]){ char m[120]; ksnprintf(m,sizeof m,"%s",s->err); s->err[0]=0; s->dead=true; wm_msgbox("Script error",m); } }

/* ---------- window ---------- */
static void sc_draw(Window *w,int cx,int cy,int cw,int ch){
    Script *s=w->data; (void)cw; (void)ch; int mx=mouse_x(), my=mouse_y();
    for(int i=0;i<s->nw;i++){ Widget *d=&s->wd[i];
        switch(d->t){
        case W_RECT: gfx_rect(cx+d->x,cy+d->y,d->w,d->h,d->color); break;
        case W_LABEL: gfx_text(cx+d->x,cy+d->y,d->text,theme.win_text); break;
        case W_BUTTON: ui_button(cx+d->x,cy+d->y,d->w,d->h,d->text,mx,my); break;
        case W_INPUT: ui_field(cx+d->x,cy+d->y,d->w,d->text,s->focus==i); break;
        case W_CHECK: ui_checkbox(cx+d->x,cy+d->y,d->val!=0,d->text); break;
        case W_SLIDER: { int span=d->mx>d->mn?d->mx-d->mn:1; int kx=d->x+(d->val-d->mn)*d->w/span;
            gfx_rrect(cx+d->x,cy+d->y+8,d->w,6,3,theme.border); gfx_rrect(cx+d->x,cy+d->y+8,kx-d->x+1,6,3,theme.accent); gfx_circle(cx+kx,cy+d->y+11,9,theme.border); gfx_circle(cx+kx,cy+d->y+11,7,theme.accent); break; }
        case W_PROGRESS: { int span=d->mx>d->mn?d->mx-d->mn:1; int fw=(d->val-d->mn)*d->w/span; gfx_rrect(cx+d->x,cy+d->y,d->w,d->h,d->h/2,theme.border); if(fw>2) gfx_rrect(cx+d->x,cy+d->y,fw,d->h,d->h/2,theme.accent); break; }
        case W_CANVAS:
            gfx_frame(cx+d->x-1,cy+d->y-1,d->w+2,d->h+2,theme.border);
            for(int j=0;j<d->h;j++){ int i0=0; while(i0<d->w){ uint32_t c=d->px[j*d->w+i0]; int i1=i0+1; while(i1<d->w&&d->px[j*d->w+i1]==c) i1++; gfx_rect(cx+d->x+i0,cy+d->y+j,i1-i0,1,c); i0=i1; } }
            break;
        }
    }
    if(s->dead) gfx_text(cx+8,cy+ch-22,"[script stopped]",RGB(200,60,60));
}
static void sc_mouse(Window *w,int lx,int ly,int b,int ev){
    Script *s=w->data; (void)b; if(s->dead) return;
    if(ev==MOUSE_DOWN){
        for(int i=s->nw-1;i>=0;i--){ Widget *d=&s->wd[i];
            if(d->t==W_BUTTON&&in_rect(lx,ly,d->x,d->y,d->w,d->h)){ call_named(s,d->hname); check(s); return; }
            if(d->t==W_INPUT&&in_rect(lx,ly,d->x,d->y,d->w,26)){ s->focus=i; return; }
            if(d->t==W_CHECK&&in_rect(lx,ly,d->x,d->y,d->w,20)){ d->val=!d->val; call_named(s,d->hname); check(s); return; }
            if(d->t==W_SLIDER&&in_rect(lx,ly-0,d->x-8,d->y,d->w+16,22)){ s->cap=i; break; }
            if(d->t==W_CANVAS&&in_rect(lx,ly,d->x,d->y,d->w,d->h)){ s->cap=i; break; }
        }
        if(s->cap<0){ s->focus=-1; return; }
    }
    if(s->cap<0) return;
    Widget *c=&s->wd[s->cap]; bool down=(ev!=MOUSE_UP);
    if(c->t==W_SLIDER){ int span=c->mx-c->mn; int v=c->mn+(lx-c->x)*span/(c->w>0?c->w:1); if(v<c->mn) v=c->mn; if(v>c->mx) v=c->mx; c->val=v; call_named(s,c->hname); if(!down) s->cap=-1; check(s); wm_dirty(); return; }
    setv(s,"mx",lx-c->x); setv(s,"my",ly-c->y); setv(s,"btn",down?1:0); call_named(s,c->hname);
    if(!down) s->cap=-1; check(s);
}
static void sc_key(Window *w,int k,int m){
    Script *s=w->data; (void)m; if(s->dead) return;
    if(s->focus>=0&&s->wd[s->focus].t==W_INPUT){
        Widget *d=&s->wd[s->focus]; size_t l=strlen(d->text);
        if(k=='\b'){ if(l) d->text[l-1]=0; } else if(k=='\n'){ call_named(s,d->hname); check(s); }
        else if(k>=32&&k<127&&l<90){ d->text[l]=(char)k; d->text[l+1]=0; }
        return;
    }
    if(s->onkey[0]){ setv(s,"key",k); call_named(s,s->onkey); check(s); }
}
static void sc_tick(Window *w){
    Script *s=w->data; if(s->dead||!s->ontimer[0]||s->timer_ms<=0) return;
    uint64_t now=timer_ticks(); if(now-s->last_timer < (uint64_t)(s->timer_ms/10)) return;
    s->last_timer=now; call_named(s,s->ontimer); wm_dirty(); check(s);
}
static void sc_close(Window *w){
    Script *s=w->data; for(int i=0;i<s->nw;i++) kfree(s->wd[i].px); kfree(s->src); kfree(s);
}
bool las_meta(const char *path,char *name,size_t nsz){
    FsNode *f=fs_find(path); if(!f||f->dir||!f->data) return false;
    const char *t=(const char*)f->data;
    for(int guard=0;*t&&guard<30;guard++){
        if(*t!='#') break;
        const char *p=t+1; while(*p==' ') p++;
        if(!strncmp(p,"name:",5)){ p+=5; while(*p==' ') p++; size_t i=0; while(*p&&*p!='\n'&&*p!='\r'&&i+1<nsz) name[i++]=*p++; name[i]=0; return i>0; }
        while(*t&&*t!='\n') t++; if(*t) t++;
    }
    return false;
}
Window *app_script(const char *path){
    FsNode *f=fs_find(path); if(!f||f->dir){ wm_msgbox("Losa OS","App file not found."); return 0; }
    if(f->size>30000){ wm_msgbox("Losa OS","App script is too large."); return 0; }
    Script *s=kzalloc(sizeof *s); if(!s) return 0;
    s->src=kmalloc(f->size+1); if(!s->src){ kfree(s); return 0; } if(f->size) memcpy(s->src,f->data,f->size); s->src[f->size]=0;
    s->focus=-1; s->cap=-1; s->ww=420; s->wh=300;
    if(!las_meta(path,s->name,sizeof s->name)){ const char *b=path; for(const char *c=path;*c;c++) if(*c=='/') b=c+1; strlcpy_(s->name,b,sizeof s->name); }
    load(s);
    if(!s->dead){ int pc=0; while(pc>=0&&pc<s->nl&&!is_label(s->line[pc])){ if(declare(s,s->line[pc])) pc++; else pc=exec(s,pc); } }
    if(!s->dead) call_named(s,"start");
    if(s->dead){ char m[120]; ksnprintf(m,sizeof m,"%s\n%s",s->name,s->err); wm_msgbox("App error",m); for(int i=0;i<s->nw;i++) kfree(s->wd[i].px); kfree(s->src); kfree(s); return 0; }
    char icon[24]; ksnprintf(icon,sizeof icon,"app:%s",s->name);
    if(s->ww<120) s->ww=120; if(s->wh<60) s->wh=60;
    Window *w=wm_create_i(icon,s->title[0]?s->title:s->name,s->ww+2,s->wh+TITLE_H+2);
    if(!w){ for(int i=0;i<s->nw;i++) kfree(s->wd[i].px); kfree(s->src); kfree(s); return 0; }
    s->win=w; w->data=s; w->fixed=true; w->draw=sc_draw; w->on_mouse=sc_mouse; w->on_key=sc_key; w->on_tick=sc_tick; w->on_close=sc_close;
    return w;
}
