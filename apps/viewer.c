/* Losa OS - Image Viewer (uncompressed BMP, 24/32-bit). Left/Right = previous/next image in the folder. */
#include "ui.h"
#include "fs.h"
typedef struct { char path[128]; uint32_t *img; int iw, ih; uint32_t *fit; int fw, fh, vw, vh; char err[48]; } View;
static void freeimg(View *v){ kfree(v->img); kfree(v->fit); v->img=v->fit=0; }
static bool load(View *v){
    freeimg(v); v->err[0]=0; FsNode *f=fs_find(v->path); if(!f||f->dir||f->size<54){ strlcpy_(v->err,"Cannot read file",sizeof v->err); return false; }
    const uint8_t *d=f->data; if(d[0]!='B'||d[1]!='M'){ strlcpy_(v->err,"Not a BMP file",sizeof v->err); return false; }
    uint32_t off,w,h,comp; uint16_t bpp; memcpy(&off,d+10,4); memcpy(&w,d+18,4); memcpy(&h,d+22,4); memcpy(&bpp,d+28,2); memcpy(&comp,d+30,4);
    bool flip=true; int ih=(int)h; if(ih<0){ ih=-ih; flip=false; }
    if(comp!=0||(bpp!=24&&bpp!=32)||w<1||w>4096||ih<1||ih>4096){ strlcpy_(v->err,"Only uncompressed 24/32-bit BMP",sizeof v->err); return false; }
    int bytes=bpp/8, row=((int)w*bytes+3)&~3; if((size_t)off+(size_t)row*ih>f->size){ strlcpy_(v->err,"File is truncated",sizeof v->err); return false; }
    v->img=kmalloc((size_t)w*ih*4); if(!v->img){ strlcpy_(v->err,"Out of memory",sizeof v->err); return false; }
    for(int y=0;y<ih;y++){ const uint8_t *s=d+off+(size_t)(flip?ih-1-y:y)*row; for(int x=0;x<(int)w;x++) v->img[y*w+x]=((uint32_t)s[x*bytes+2]<<16)|((uint32_t)s[x*bytes+1]<<8)|s[x*bytes]; }
    v->iw=(int)w; v->ih=ih; return true;
}
static void fit(View *v,int vw,int vh){
    if(!v->img||(v->fit&&v->vw==vw&&v->vh==vh)) return; kfree(v->fit);
    int fw=vw, fh=v->ih*vw/v->iw; if(fh>vh){ fh=vh; fw=v->iw*vh/v->ih; } if(fw>v->iw){ fw=v->iw; fh=v->ih; } if(fw<1) fw=1; if(fh<1) fh=1;
    v->fit=kmalloc((size_t)fw*fh*4); v->fw=fw; v->fh=fh; v->vw=vw; v->vh=vh; if(!v->fit) return;
    for(int y=0;y<fh;y++) for(int x=0;x<fw;x++) v->fit[y*fw+x]=v->img[(y*v->ih/fh)*v->iw+(x*v->iw/fw)];
}
static void v_draw(Window *w,int cx,int cy,int cw,int ch){
    View *v=w->data; gfx_rect(cx,cy,cw,ch,RGB(24,26,34));
    if(!v->img){ gfx_text_center(cx,cy+ch/2-8,cw,v->err[0]?v->err:"No image",RGB(220,224,236)); return; }
    fit(v,cw-16,ch-44); if(v->fit) gfx_blit(cx+(cw-v->fw)/2,cy+8+(ch-44-v->fh)/2,v->fw,v->fh,v->fit);
    char b[160]; ksnprintf(b,sizeof b,"%s   %dx%d",v->path,v->iw,v->ih); gfx_rect(cx,cy+ch-30,cw,30,RGB(36,39,52)); gfx_text(cx+12,cy+ch-24,b,RGB(210,214,228));
    gfx_text(cx+cw-170,cy+ch-24,"< > : previous / next",RGB(140,146,166));
}
static void v_key(Window *w,int k,int m){
    View *v=w->data; (void)m; if(k!=KEY_LEFT&&k!=KEY_RIGHT) return;
    FsNode *f=fs_find(v->path); if(!f||!f->parent) return; FsNode *pick=0, *prev=0; bool found=false;
    for(FsNode *c=f->parent->child;c;c=c->next){ size_t l=strlen(c->name); if(c->dir||l<5||strcmp(c->name+l-4,".bmp")) continue;
        if(c==f){ found=true; if(k==KEY_LEFT){ pick=prev; break; } } else if(found&&k==KEY_RIGHT){ pick=c; break; } prev=c; }
    if(pick){ fs_path_of(pick,v->path,sizeof v->path); load(v); }
}
static void v_close(Window *w){ View *v=w->data; freeimg(v); kfree(v); }
Window *app_viewer(const char *path){
    Window *w=wm_create_i("viewer","Image Viewer",800,600); if(!w) return 0;
    View *v=kzalloc(sizeof *v); strlcpy_(v->path,path,sizeof v->path); load(v);
    const char *b=path; for(const char *c=path;*c;c++) if(*c=='/') b=c+1; ksnprintf(w->title,sizeof w->title,"Viewer - %s",b);
    w->data=v; w->draw=v_draw; w->on_key=v_key; w->on_close=v_close; return w;
}
