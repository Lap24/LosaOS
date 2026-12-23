/* Losa OS - TrueType text (stb_truetype, public domain). This file is built WITH SSE (see buildiso.ps1);
 * everything else in the kernel stays integer-only. Fonts: Roboto (Apache-2.0) loaded from /usr/share/fonts. */
#include "ui.h"
#include "fs.h"

static double my_floor(double x){ long long i=(long long)x; return (double)(i-(x<(double)i)); }
static double my_ceil(double x){ long long i=(long long)x; return (double)(i+(x>(double)i)); }
static double my_fabs(double x){ return x<0?-x:x; }
static double my_sqrt(double x){ double r; __asm__("sqrtsd %1,%0":"=x"(r):"x"(x)); return r; }
static double my_pow(double a,double b){ double r=1; int n=(int)b; if(n<0){ n=-n; a=1/a; } while(n--) r*=a; return r; }
static double my_fmod(double a,double b){ if(b==0) return 0; return a-b*(double)(long long)(a/b); }
static double my_cos(double x){ (void)x; return 1; }
static double my_acos(double x){ (void)x; return 0; }
#define STBTT_ifloor(x) ((int)my_floor(x))
#define STBTT_iceil(x) ((int)my_ceil(x))
#define STBTT_sqrt(x) my_sqrt(x)
#define STBTT_pow(x,y) my_pow(x,y)
#define STBTT_fmod(x,y) my_fmod(x,y)
#define STBTT_cos(x) my_cos(x)
#define STBTT_acos(x) my_acos(x)
#define STBTT_fabs(x) my_fabs(x)
#define STBTT_malloc(x,u) ((void)(u),kmalloc(x))
#define STBTT_free(x,u) ((void)(u),kfree(x))
#define STBTT_assert(x) ((void)0)
#define STBTT_strlen(x) strlen(x)
#define STBTT_memcpy memcpy
#define STBTT_memset memset
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

typedef struct { uint8_t *bmp; int w, h, xoff, yoff, adv; bool done; } Glyph;
typedef struct { stbtt_fontinfo info; float scale; int ascent, lh; Glyph g[96]; bool ok; } Face;
static Face faces[FONT_COUNT];
static const struct { const char *file; int px; } spec[FONT_COUNT]={
    { "/usr/share/fonts/Roboto-Regular.ttf", 14 }, { "/usr/share/fonts/Roboto-Regular.ttf", 12 },
    { "/usr/share/fonts/Roboto-Bold.ttf", 14 },    { "/usr/share/fonts/Roboto-Bold.ttf", 30 }, { "/usr/share/fonts/Roboto-Bold.ttf", 20 }, { "/usr/share/fonts/Roboto-Bold.ttf", 72 } };
static bool any_ok;

void ttf_init(void){
    for(int i=0;i<FONT_COUNT;i++){
        FsNode *f=fs_find(spec[i].file); if(!f||!f->data) continue;
        Face *fc=&faces[i]; if(!stbtt_InitFont(&fc->info,f->data,stbtt_GetFontOffsetForIndex(f->data,0))) continue;
        fc->scale=stbtt_ScaleForPixelHeight(&fc->info,(float)spec[i].px);
        int a,d,g; stbtt_GetFontVMetrics(&fc->info,&a,&d,&g);
        fc->ascent=(int)(a*fc->scale+0.5f); fc->lh=(int)((a-d)*fc->scale+0.5f); fc->ok=true; any_ok=true;
    }
    kprintf("ttf: fonts %s\n",any_ok?"loaded":"missing (using bitmap font)");
}
bool ttf_ready(void){ return any_ok && faces[FONT_REG].ok; }
static Glyph *glyph(Face *f,int c){
    if(c<32||c>126) c='?'; Glyph *g=&f->g[c-32];
    if(!g->done){
        g->done=true; int adv,lsb; stbtt_GetCodepointHMetrics(&f->info,c,&adv,&lsb); g->adv=(int)(adv*f->scale+0.5f);
        g->bmp=stbtt_GetCodepointBitmap(&f->info,f->scale,f->scale,c,&g->w,&g->h,&g->xoff,&g->yoff);
    }
    return g;
}
int ttf_line_h(int font){ return faces[font].ok?faces[font].lh:16; }
int ttf_text_w(int font,const char *s){ Face *f=&faces[font]; if(!f->ok) return (int)strlen(s)*8; int w=0; for(;*s;s++) w+=glyph(f,(uint8_t)*s)->adv; return w; }
void ttf_text(int font,int x,int y,const char *s,Color c){
    Face *f=&faces[font]; if(!f->ok) return;
    int base=y+f->ascent;
    for(;*s;s++){
        Glyph *g=glyph(f,(uint8_t)*s);
        if(g->bmp) for(int j=0;j<g->h;j++) for(int i=0;i<g->w;i++){ int a=g->bmp[j*g->w+i]; if(a) gfx_pixel_a(x+g->xoff+i,base+g->yoff+j,c,a); }
        x+=g->adv;
    }
}
