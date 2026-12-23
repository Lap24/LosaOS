/* Losa OS - software renderer: back buffer, primitives, 8x8 font, themes, wallpapers, widgets */
#include "ui.h"
#include "fs.h"
#include "font8x8_basic.h"

int gfx_w, gfx_h;
static uint32_t *bb, *wall;
static int cx0, cy0, cx1, cy1;

void gfx_init(void){
    gfx_w=(int)g_boot.fb_w; gfx_h=(int)g_boot.fb_h;
    bb=kzalloc((size_t)gfx_w*gfx_h*4); wall=kzalloc((size_t)gfx_w*gfx_h*4);
    if(!bb||!wall) panic("out of memory for back buffer");
    gfx_noclip(); input_mouse_bounds(gfx_w,gfx_h);
    settings_load(); theme_apply();
}
void gfx_present(void){ video_present(bb); }
void gfx_clip(int x,int y,int w,int h){ cx0=x<0?0:x; cy0=y<0?0:y; cx1=x+w>gfx_w?gfx_w:x+w; cy1=y+h>gfx_h?gfx_h:y+h; }
void gfx_noclip(void){ cx0=0; cy0=0; cx1=gfx_w; cy1=gfx_h; }
void gfx_pixel(int x,int y,Color c){ if(x>=cx0&&y>=cy0&&x<cx1&&y<cy1) bb[y*gfx_w+x]=c; }
void gfx_rect(int x,int y,int w,int h,Color c){
    int x0=x<cx0?cx0:x, y0=y<cy0?cy0:y, x1=x+w>cx1?cx1:x+w, y1=y+h>cy1?cy1:y+h;
    for(int j=y0;j<y1;j++){ uint32_t *p=bb+j*gfx_w; for(int i=x0;i<x1;i++) p[i]=c; }
}
void gfx_rect_a(int x,int y,int w,int h,Color c,int a){
    int x0=x<cx0?cx0:x, y0=y<cy0?cy0:y, x1=x+w>cx1?cx1:x+w, y1=y+h>cy1?cy1:y+h; if(a<=0) return; if(a>255) a=255;
    uint32_t rb=(c&0xFF00FF)*a, g=(c&0x00FF00)*a; int ia=256-a;
    for(int j=y0;j<y1;j++){ uint32_t *p=bb+j*gfx_w; for(int i=x0;i<x1;i++){
        uint32_t d=p[i]; p[i]=((((d&0xFF00FF)*ia+rb)>>8)&0xFF00FF)|((((d&0x00FF00)*ia+g)>>8)&0x00FF00); } }
}
void gfx_frame(int x,int y,int w,int h,Color c){ gfx_rect(x,y,w,1,c); gfx_rect(x,y+h-1,w,1,c); gfx_rect(x,y,1,h,c); gfx_rect(x+w-1,y,1,h,c); }
static int isqrt(int v){ int r=0; while((r+1)*(r+1)<=v) r++; return r; }
static int corner(int r,int d){ if(r<=0||d>=r) return 0; int dy=r-d-1; return r-isqrt(r*r-dy*dy); }  /* d = rows from edge */
static int row_inset(int j,int h,int rt,int rb){ if(j<rt) return corner(rt,j); if(j>=h-rb) return corner(rb,h-1-j); return 0; }
void gfx_rrect_ex(int x,int y,int w,int h,int rt,int rb,Color c){
    if(rt*2>w) rt=w/2; if(rb*2>w) rb=w/2; if(rt+rb>h){ rt=h/2; rb=h/2; }
    for(int j=0;j<h;j++){ int in=row_inset(j,h,rt,rb); gfx_rect(x+in,y+j,w-2*in,1,c); }
}
void gfx_rrect(int x,int y,int w,int h,int r,Color c){ gfx_rrect_ex(x,y,w,h,r,r,c); }
void gfx_rrect_a(int x,int y,int w,int h,int r,Color c,int a){
    if(r*2>h) r=h/2; if(r*2>w) r=w/2;
    for(int j=0;j<h;j++){ int in=row_inset(j,h,r,r); gfx_rect_a(x+in,y+j,w-2*in,1,c,a); }
}
void gfx_circle(int cx,int cy,int r,Color c){ for(int dy=-r;dy<=r;dy++){ int dx=isqrt(r*r-dy*dy); gfx_rect(cx-dx,cy+dy,dx*2+1,1,c); } }
void gfx_line(int x0,int y0,int x1,int y1,int t,Color c){
    int dx=x1>x0?x1-x0:x0-x1, dy=y1>y0?y0-y1:y1-y0, sx=x0<x1?1:-1, sy=y0<y1?1:-1, err=dx+dy;
    for(;;){ gfx_rect(x0-t/2,y0-t/2,t,t,c); if(x0==x1&&y0==y1) break; int e2=2*err; if(e2>=dy){ err+=dy; x0+=sx; } if(e2<=dx){ err+=dx; y0+=sy; } }
}
Color gfx_blend(Color a,Color b,int t){
    int r=((a>>16&255)*(256-t)+(b>>16&255)*t)>>8, g=((a>>8&255)*(256-t)+(b>>8&255)*t)>>8, bl=((a&255)*(256-t)+(b&255)*t)>>8;
    return RGB(r,g,bl);
}
void gfx_gradient(int x,int y,int w,int h,Color top,Color bot){ for(int j=0;j<h;j++) gfx_rect(x,y+j,w,1,gfx_blend(top,bot,h>1?j*256/(h-1):0)); }
void gfx_shadow(int x,int y,int w,int h){      /* soft shadow: thin translucent rings around the rectangle */
    for(int k=1;k<=9;k++){
        int a=46-k*5; if(a<=0) break; int oy=5;
        gfx_rect_a(x-k,y-k+oy,w+2*k,1,0,a); gfx_rect_a(x-k,y+h+k-1+oy,w+2*k,1,0,a);
        gfx_rect_a(x-k,y-k+oy+1,1,h+2*k-2,0,a); gfx_rect_a(x+w+k-1,y-k+oy+1,1,h+2*k-2,0,a);
    }
}
void gfx_pixel_a(int x,int y,Color c,int a){
    if(x<cx0||y<cy0||x>=cx1||y>=cy1) return; uint32_t *p=&bb[y*gfx_w+x], d=*p; a+=a>>7; int ia=256-a;
    *p=((((d&0xFF00FF)*ia+(c&0xFF00FF)*a)>>8)&0xFF00FF)|((((d&0x00FF00)*ia+(c&0x00FF00)*a)>>8)&0x00FF00);
}
void gfx_char(int x,int y,char ch,Color c){
    if((uint8_t)ch>127) ch='?';
    const char *g=font8x8_basic[(int)ch];
    for(int r=0;r<8;r++){ uint8_t bits=(uint8_t)g[r]; for(int i=0;i<8;i++) if(bits&(1<<i)){ gfx_pixel(x+i,y+r*2,c); gfx_pixel(x+i,y+r*2+1,c); } }
}
void gfx_mono(int x,int y,const char *s,Color c){ for(;*s;s++,x+=CW) gfx_char(x,y,*s,c); }
int gfx_mono_w(const char *s){ return (int)strlen(s)*CW; }
static void bitmap_big(int x,int y,const char *s,Color c){
    for(;*s;s++,x+=16){ const char *g=font8x8_basic[(uint8_t)*s>127?'?':(int)*s];
        for(int r=0;r<8;r++) for(int i=0;i<8;i++) if(((uint8_t)g[r])&(1<<i)) gfx_rect(x+i*2,y+r*4,2,4,c); }
}
void gfx_text(int x,int y,const char *s,Color c){ if(ttf_ready()) ttf_text(FONT_REG,x,y,s,c); else gfx_mono(x,y,s,c); }
void gfx_text_bold(int x,int y,const char *s,Color c){ if(ttf_ready()) ttf_text(FONT_BOLD,x,y,s,c); else gfx_mono(x,y,s,c); }
void gfx_text_small(int x,int y,const char *s,Color c){ if(ttf_ready()) ttf_text(FONT_SMALL,x,y+2,s,c); else gfx_mono(x,y,s,c); }
void gfx_text_big(int x,int y,const char *s,Color c){ if(ttf_ready()) ttf_text(FONT_BIG,x,y,s,c); else bitmap_big(x,y,s,c); }
void gfx_text_head(int x,int y,const char *s,Color c){ if(ttf_ready()) ttf_text(FONT_HEAD,x,y,s,c); else gfx_mono(x,y,s,c); }
int gfx_text_w(const char *s){ return ttf_ready()?ttf_text_w(FONT_REG,s):(int)strlen(s)*CW; }
int gfx_text_bold_w(const char *s){ return ttf_ready()?ttf_text_w(FONT_BOLD,s):(int)strlen(s)*CW; }
int gfx_text_small_w(const char *s){ return ttf_ready()?ttf_text_w(FONT_SMALL,s):(int)strlen(s)*CW; }
int gfx_text_big_w(const char *s){ return ttf_ready()?ttf_text_w(FONT_BIG,s):(int)strlen(s)*16; }
void gfx_text_huge(int x,int y,const char *s,Color c){ if(ttf_ready()) ttf_text(FONT_HUGE,x,y,s,c); else bitmap_big(x,y,s,c); }
int gfx_text_huge_w(const char *s){ return ttf_ready()?ttf_text_w(FONT_HUGE,s):(int)strlen(s)*16; }
int gfx_text_head_w(const char *s){ return ttf_ready()?ttf_text_w(FONT_HEAD,s):(int)strlen(s)*CW; }
void gfx_text_center(int x,int y,int w,const char *s,Color c){ gfx_text(x+(w-gfx_text_w(s))/2,y,s,c); }

/* ---------------- settings + theme ---------------- */
Theme theme; Settings g_set={ 0,-1,0,0,0,1,1,1 };
const char *theme_names[THEME_COUNT]={ "Dawn","Dusk","Forest","Slate" };
const char *accent_names[ACCENT_COUNT]={ "Blue","Purple","Green","Orange","Red","Pink","Teal","Slate" };
const char *wall_names[WALL_COUNT]={ "Gradient","Aurora","Mountains","Grid","Solid" };
const Color accent_palette[ACCENT_COUNT]={ RGB(52,120,220),RGB(150,90,220),RGB(40,160,110),RGB(235,130,40),RGB(220,70,70),RGB(230,90,160),RGB(30,170,180),RGB(110,120,140) };
void theme_set(int p){ g_set.preset=p%THEME_COUNT; g_set.accent=-1; theme_apply(); }
void theme_apply(void){
    static const Color pre[THEME_COUNT][3]={
        { RGB(20,32,80), RGB(64,110,170), RGB(52,120,220) }, { RGB(40,20,70), RGB(150,80,140), RGB(150,90,220) },
        { RGB(14,44,36), RGB(70,140,110), RGB(40,160,110) }, { RGB(22,24,30), RGB(70,76,90),   RGB(110,120,140) } };
    int p=g_set.preset%THEME_COUNT; if(p<0) p=0;
    Color acc=g_set.accent>=0&&g_set.accent<ACCENT_COUNT ? accent_palette[g_set.accent] : pre[p][2];
    theme.accent=acc; theme.accent_dark=gfx_blend(acc,RGB(0,0,0),105);
    if(g_set.accent>=0){ theme.desk_top=gfx_blend(RGB(10,14,26),acc,60); theme.desk_bot=gfx_blend(RGB(24,30,52),acc,150); }
    else { theme.desk_top=pre[p][0]; theme.desk_bot=pre[p][1]; }
    theme.panel=RGB(22,25,34); theme.panel_text=RGB(236,239,246);
    if(g_set.dark){
        theme.win_bg=RGB(36,39,50); theme.win_text=RGB(226,229,238); theme.button=RGB(58,62,78); theme.button_hot=RGB(78,86,112);
        theme.field=RGB(26,28,37); theme.border=RGB(14,16,22); theme.bar=RGB(46,50,64); theme.muted=RGB(144,150,170);
    } else {
        theme.win_bg=RGB(244,245,248); theme.win_text=RGB(28,30,40); theme.button=RGB(228,231,239); theme.button_hot=RGB(204,216,244);
        theme.field=RGB(255,255,255); theme.border=RGB(160,166,182); theme.bar=RGB(230,233,240); theme.muted=RGB(100,106,122);
    }
    theme.sel=gfx_blend(theme.win_bg,acc,g_set.dark?90:70);
    if(bb && wall) gfx_wallpaper_render();
}
static int kv_int(const char *t,const char *key,int def){
    size_t kl=strlen(key);
    for(const char *p=t;*p;){ if(!strncmp(p,key,kl)&&p[kl]=='=') return katoi(p+kl+1); while(*p&&*p!='\n') p++; if(*p) p++; }
    return def;
}
void settings_load(void){
    const char *t=fs_text("/etc/losa/settings.conf"); if(!t) return;
    g_set.preset=kv_int(t,"preset",0)%THEME_COUNT; g_set.accent=kv_int(t,"accent",-1); g_set.dark=kv_int(t,"dark",0)!=0;
    g_set.wallpaper=kv_int(t,"wallpaper",0)%WALL_COUNT; g_set.taskbar_top=kv_int(t,"taskbar_top",0)!=0;
    g_set.clock24=kv_int(t,"clock24",1)!=0; g_set.show_icons=kv_int(t,"show_icons",1)!=0; g_set.widget=kv_int(t,"widget",1)!=0;
    if(g_set.preset<0) g_set.preset=0; if(g_set.wallpaper<0) g_set.wallpaper=0;
}
void settings_save(void){
    char b[240]; int n=ksnprintf(b,sizeof b,"preset=%d\naccent=%d\ndark=%d\nwallpaper=%d\ntaskbar_top=%d\nclock24=%d\nshow_icons=%d\nwidget=%d\n",
        g_set.preset,g_set.accent,g_set.dark,g_set.wallpaper,g_set.taskbar_top,g_set.clock24,g_set.show_icons,g_set.widget);
    fs_write("/etc/losa/settings.conf",b,(size_t)n);
}

/* ---------------- wallpapers (rendered once into a cache) ---------------- */
static int hash8(int i){ unsigned v=(unsigned)i*2654435761u; v^=v>>15; v*=2246822519u; v^=v>>13; return (int)(v&255); }
static int noise(int x,int scale){ int i=x/scale, f=x%scale; int a=hash8(i), b=hash8(i+1); int t=f*256/scale; t=t*t*(768-2*t)>>16; return a+((b-a)*t>>8); }
static void blob(int cx,int cy,int R,Color c,int peak){
    for(int y=cy-R;y<=cy+R;y++){ if(y<0||y>=gfx_h) continue;
        for(int x=cx-R;x<=cx+R;x++){ if(x<0||x>=gfx_w) continue;
            int dx=x-cx, dy=y-cy, d2=dx*dx+dy*dy; if(d2>=R*R) continue;
            int a=peak*(R*R-d2)/(R*R); a=a*a/255; if(a<=0) continue;
            uint32_t *p=&bb[y*gfx_w+x], d=*p; int ia=256-a;
            *p=((((d&0xFF00FF)*ia+(c&0xFF00FF)*a)>>8)&0xFF00FF)|((((d&0x00FF00)*ia+(c&0x00FF00)*a)>>8)&0x00FF00); } }
}
void gfx_wallpaper_render(void){
    uint32_t *saved=bb; bb=wall; int sx0=cx0,sy0=cy0,sx1=cx1,sy1=cy1; gfx_noclip();
    Color t=theme.desk_top, b=theme.desk_bot, acc=theme.accent;
    switch(g_set.wallpaper){
    case 0: gfx_gradient(0,0,gfx_w,gfx_h,t,b); blob(gfx_w*7/10,gfx_h*3/10,gfx_h*6/10,gfx_blend(b,RGB(255,255,255),70),150); break;
    case 1:
        gfx_gradient(0,0,gfx_w,gfx_h,RGB(8,10,22),gfx_blend(RGB(14,18,40),t,120));
        blob(gfx_w*25/100,gfx_h*60/100,gfx_h*70/100,acc,200); blob(gfx_w*70/100,gfx_h*35/100,gfx_h*60/100,gfx_blend(acc,RGB(60,220,200),150),170);
        blob(gfx_w*55/100,gfx_h*90/100,gfx_h*55/100,gfx_blend(acc,RGB(230,90,200),140),150); break;
    case 2:
        gfx_gradient(0,0,gfx_w,gfx_h,gfx_blend(t,RGB(0,0,0),30),gfx_blend(b,RGB(255,190,140),70));
        gfx_circle(gfx_w*72/100,gfx_h*32/100,gfx_h/11,gfx_blend(RGB(255,236,200),b,40));
        for(int l=0;l<3;l++){
            Color c=gfx_blend(gfx_blend(t,b,128),RGB(0,0,0),60+l*60); int base=gfx_h*(52+l*14)/100, amp=gfx_h*(26-l*5)/100, sc=140-l*35;
            for(int x=0;x<gfx_w;x++){ int h=noise(x+l*977,sc)*amp/255; gfx_rect(x,base-h+ (l*20),1,gfx_h,c); }
        } break;
    case 3:
        gfx_gradient(0,0,gfx_w,gfx_h,RGB(8,10,20),gfx_blend(RGB(16,20,38),t,110));
        blob(gfx_w/2,gfx_h*100/100,gfx_h*80/100,acc,150);
        for(int x=0;x<gfx_w;x+=48) gfx_rect_a(x,0,1,gfx_h,acc,34);
        for(int y=0;y<gfx_h;y+=48) gfx_rect_a(0,y,gfx_w,1,acc,34); break;
    default: gfx_rect(0,0,gfx_w,gfx_h,theme.accent_dark); break;
    }
    bb=saved; cx0=sx0; cy0=sy0; cx1=sx1; cy1=sy1;
}
void gfx_wallpaper_draw(void){ memcpy(bb,wall,(size_t)gfx_w*gfx_h*4); }

/* ---------------- widgets ---------------- */
bool ui_button(int x,int y,int w,int h,const char *label,int mx,int my){
    bool hot=in_rect(mx,my,x,y,w,h);
    gfx_rrect(x,y,w,h,5,theme.border); gfx_rrect(x+1,y+1,w-2,h-2,4,hot?theme.button_hot:theme.button);
    gfx_text(x+(w-gfx_text_w(label))/2,y+(h-CH)/2,label,theme.win_text);
    return hot;
}
void ui_checkbox(int x,int y,bool on,const char *label){
    gfx_rrect(x,y+1,16,16,4,theme.border); gfx_rrect(x+1,y+2,14,14,3,theme.field);
    if(on) gfx_rrect(x+4,y+5,8,8,2,theme.accent);
    gfx_text(x+26,y,label,theme.win_text);
}
void ui_field(int x,int y,int w,const char *text,bool focus){
    gfx_rrect(x,y,w,26,5,focus?theme.accent:theme.border); gfx_rrect(x+1,y+1,w-2,24,4,theme.field);
    gfx_clip(x+4,y,w-8,26); gfx_text(x+8,y+5,text,theme.win_text);
    if(focus && ((timer_ticks()/50)&1)) gfx_rect(x+8+gfx_text_w(text),y+5,2,16,theme.win_text);
    gfx_noclip();
}

/* ---------------- panic screen: straight to the hardware framebuffer ---------------- */
void gfx_panic(const char *msg){
    if(!g_boot.fb) return;
    uint32_t W=g_boot.fb_w,H=g_boot.fb_h;
    for(uint32_t y=0;y<H;y++){ uint32_t *r=(uint32_t*)((uint8_t*)g_boot.fb+(uint64_t)y*g_boot.fb_pitch); for(uint32_t x=0;x<W;x++) r[x]=0x00A01818; }
    const char *title="LOSA OS - KERNEL PANIC"; int cx=24, cy=24;
    for(int pass=0;pass<2;pass++){
        const char *s= pass?msg:title; int x=cx,y=pass?cy+48:cy;
        for(;*s;s++){
            if(*s=='\n'||x>(int)W-40){ x=cx; y+=24; if(*s=='\n') continue; }
            const char *g=font8x8_basic[(uint8_t)*s>127?'?':(int)*s];
            for(int r=0;r<8;r++) for(int i=0;i<8;i++) if(((uint8_t)g[r])&(1<<i))
                for(int a=0;a<2;a++) for(int b=0;b<2;b++){
                    uint32_t *px=(uint32_t*)((uint8_t*)g_boot.fb+(uint64_t)(y+r*2+a)*g_boot.fb_pitch)+(x+i*2+b);
                    *px=0x00FFFFFF;
                }
            x+=16;
        }
    }
}

/* ---------------- screenshot: 24-bit BMP of the current back buffer ---------------- */
bool gfx_save_screenshot(char *path_out,size_t n){
    DateTime d; rtc_read(&d); char path[96];
    ksnprintf(path,sizeof path,"/home/losa/Pictures/shot-%04d%02d%02d-%02d%02d%02d.bmp",d.year,d.month,d.day,d.hour,d.min,d.sec);
    int row=(gfx_w*3+3)&~3; size_t size=54+(size_t)row*gfx_h; uint8_t *f=kzalloc(size); if(!f) return false;
    f[0]='B'; f[1]='M'; uint32_t v=(uint32_t)size; memcpy(f+2,&v,4); v=54; memcpy(f+10,&v,4); v=40; memcpy(f+14,&v,4);
    v=(uint32_t)gfx_w; memcpy(f+18,&v,4); v=(uint32_t)gfx_h; memcpy(f+22,&v,4); f[26]=1; f[28]=24; v=(uint32_t)(row*gfx_h); memcpy(f+34,&v,4);
    for(int y=0;y<gfx_h;y++){ uint8_t *o=f+54+(size_t)(gfx_h-1-y)*row; for(int x=0;x<gfx_w;x++){ uint32_t c=bb[y*gfx_w+x]; o[x*3]=(uint8_t)c; o[x*3+1]=(uint8_t)(c>>8); o[x*3+2]=(uint8_t)(c>>16); } }
    bool ok=fs_write(path,f,size)==0; kfree(f); if(ok&&path_out) strlcpy_(path_out,path,n); return ok;
}

void gfx_blit(int x,int y,int w,int h,const uint32_t *px){
    for(int j=0;j<h;j++){ int yy=y+j; if(yy<cy0||yy>=cy1) continue; int x0=x<cx0?cx0:x, x1=x+w>cx1?cx1:x+w; if(x1<=x0) continue;
        memcpy(&bb[yy*gfx_w+x0],&px[j*w+(x0-x)],(size_t)(x1-x0)*4); }
}
static const short sin_tab[91]={0,17,35,52,70,87,105,122,139,156,174,191,208,225,242,259,276,292,309,326,342,358,375,391,407,423,438,454,469,485,500,515,530,545,559,574,588,602,616,629,643,656,669,682,695,707,719,731,743,755,766,777,788,799,809,819,829,839,848,857,866,875,883,891,899,906,914,921,927,934,940,946,951,956,961,966,970,974,978,982,985,988,990,993,995,996,998,999,999,1000,1000};
int isin(int d){ d%=360; if(d<0) d+=360; if(d<=90) return sin_tab[d]; if(d<=180) return sin_tab[180-d]; if(d<=270) return -sin_tab[d-180]; return -sin_tab[360-d]; }
int icos(int d){ return isin(d+90); }
