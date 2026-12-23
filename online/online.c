/* Losa OS - online services + the "Online" app */
#include "online.h"
#include "ui.h"
#include "fs.h"

#define CONF "/etc/online/servers.conf"
int online_servers(OnlineServer *out,int max){
    const char *t=fs_text(CONF); int n=0; if(!t) return 0;
    while(*t&&n<max){
        char line[200]; int i=0; while(*t&&*t!='\n'){ if(i<199) line[i++]=*t; t++; } line[i]=0; if(*t) t++;
        if(line[0]=='#'||!line[0]) continue;
        char *f[4]; int k=0; f[k++]=line; for(char *p=line;*p&&k<4;p++) if(*p=='|'){ *p=0; f[k++]=p+1; }
        if(k<4) continue;
        for(int j=0;j<4;j++){ while(*f[j]==' ') f[j]++; char *e=f[j]+strlen(f[j]); while(e>f[j]&&e[-1]==' ') *--e=0; }
        strlcpy_(out[n].name,f[0],sizeof out[n].name); strlcpy_(out[n].host,f[1],sizeof out[n].host);
        out[n].port=katoi(f[2]); strlcpy_(out[n].purpose,f[3],sizeof out[n].purpose); n++;
    }
    return n;
}
bool online_nic_present(char *desc,size_t n){
    for(int i=0;i<pci_count();i++){ const PciDev *d=pci_get(i); if(d->cls==2){ ksnprintf(desc,n,"%04x:%04x (%s)",d->vendor,d->device,pci_class_name(d->cls,d->sub)); return true; } }
    strlcpy_(desc,"none detected",n); return false;
}
int online_connect(const OnlineServer *s){ (void)s; return -1; }

typedef struct { OnlineServer srv[8]; int n; char nic[64]; bool has_nic; char status[96]; } Online;
static void o_draw(Window *w,int cx,int cy,int cw,int ch){
    Online *o=w->data; (void)ch; char l[160];
    gfx_text(cx+16,cy+14,"Network adapter:",theme.win_text);
    gfx_text(cx+16+17*CW,cy+14,o->nic,o->has_nic?RGB(30,130,60):RGB(180,60,50));
    gfx_text(cx+16,cy+36,"Network stack:   not implemented yet (drivers/ has no NIC driver)",theme.win_text);
    gfx_rect(cx+16,cy+64,cw-32,1,theme.border);
    gfx_mono(cx+16,cy+74,"Server              Host                          Purpose",theme.win_text);
    for(int i=0;i<o->n;i++){
        ksnprintf(l,sizeof l,"%-19s %-29s %s",o->srv[i].name,o->srv[i].host,o->srv[i].purpose);
        gfx_mono(cx+16,cy+98+i*22,l,theme.win_text);
    }
    ui_button(cx+16,cy+98+o->n*22+16,160,30,"Check connection",mouse_x(),mouse_y());
    gfx_text(cx+190,cy+98+o->n*22+23,o->status,theme.win_text);
}
static void o_mouse(Window *w,int lx,int ly,int b,int ev){
    Online *o=w->data; (void)b; if(ev!=MOUSE_DOWN) return;
    if(in_rect(lx,ly,16,98+o->n*22+16,160,30)){
        int r=o->n?online_connect(&o->srv[0]):-1;
        strlcpy_(o->status,r==0?"Connected":"Offline: no network stack in this build",sizeof o->status);
    }
}
static void o_close(Window *w){ kfree(w->data); }
Window *app_online(void){
    Window *w=wm_create_i("online","Online",720,380); if(!w) return 0;
    Online *o=kzalloc(sizeof *o); o->n=online_servers(o->srv,8); o->has_nic=online_nic_present(o->nic,sizeof o->nic);
    w->data=o; w->draw=o_draw; w->on_mouse=o_mouse; w->on_close=o_close; return w;
}
