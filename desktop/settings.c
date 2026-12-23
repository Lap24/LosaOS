/* Losa OS - Settings: appearance, desktop behaviour, system version + updates */
#include "ui.h"
#include "repo.h"
#include "fs.h"

typedef struct { int tab; SysUpdate up[8]; int nup; char msg[110]; } SetUi;
static const char *tabs[3]={ "Appearance","Desktop","System" };

static void toggle_btn(int cx,int cy,int lx,int ly,int w,const char *label,bool on){
    int x=cx+lx,y=cy+ly; bool hot=in_rect(mouse_x(),mouse_y(),x,y,w,32);
    gfx_rrect(x,y,w,32,7,on?theme.accent:theme.border);
    gfx_rrect(x+1,y+1,w-2,30,6,on?theme.accent:(hot?theme.button_hot:theme.button));
    gfx_text_center(x,y+8,w,label,on?RGB(255,255,255):theme.win_text);
}
static void wall_thumb(int x,int y,int w,int h,int style,bool on){
    gfx_rrect(x,y,w,h,8,on?theme.accent:theme.border); x+=2; y+=2; w-=4; h-=4;
    gfx_clip(x,y,w,h);
    switch(style){
    case 0: gfx_gradient(x,y,w,h,theme.desk_top,theme.desk_bot); break;
    case 1: gfx_rect(x,y,w,h,RGB(10,12,28)); gfx_circle(x+w/3,y+h*2/3,h/2,gfx_blend(RGB(10,12,28),theme.accent,150)); gfx_circle(x+w*2/3,y+h/3,h/3,gfx_blend(RGB(10,12,28),RGB(60,220,200),110)); break;
    case 2: gfx_gradient(x,y,w,h,theme.desk_top,gfx_blend(theme.desk_bot,RGB(255,190,140),80)); for(int i=0;i<w;i++) gfx_rect(x+i,y+h-8-((i*7)%18)-(i<w/2?i/6:(w-i)/6),1,40,RGB(20,26,40)); break;
    case 3: gfx_rect(x,y,w,h,RGB(10,12,24)); for(int i=0;i<w;i+=12) gfx_rect(x+i,y,1,h,gfx_blend(RGB(10,12,24),theme.accent,90)); for(int j=0;j<h;j+=12) gfx_rect(x,y+j,w,1,gfx_blend(RGB(10,12,24),theme.accent,90)); break;
    default: gfx_rect(x,y,w,h,theme.accent_dark); break;
    }
    gfx_noclip();
}
static void s_draw(Window *w,int cx,int cy,int cw,int ch){
    SetUi *s=w->data; int mx=mouse_x(), my=mouse_y(); (void)mx; (void)my;
    gfx_rect(cx,cy,cw,44,theme.bar);
    for(int i=0;i<3;i++){ int x=cx+14+i*128; if(i==s->tab){ gfx_rrect(x,cy+8,120,32,8,theme.accent); gfx_text_center(x,cy+16,120,tabs[i],RGB(255,255,255)); } else gfx_text_center(x,cy+16,120,tabs[i],theme.win_text); }
    gfx_rect(cx,cy+44,cw,1,theme.border);
    char l[160];
    if(s->tab==0){
        gfx_text(cx+20,cy+58,"Theme",theme.win_text);
        for(int i=0;i<THEME_COUNT;i++) toggle_btn(cx,cy,20+i*112,80,104,theme_names[i],g_set.preset==i&&g_set.accent<0);
        gfx_text(cx+20,cy+128,"Accent color",theme.win_text);
        gfx_circle(cx+34,cy+164,15,g_set.accent<0?theme.accent:theme.border); gfx_circle(cx+34,cy+164,12,gfx_blend(theme.desk_top,theme.desk_bot,128)); gfx_text(cx+30,cy+156,"A",RGB(255,255,255));
        for(int i=0;i<ACCENT_COUNT;i++){ int x=cx+84+i*44; if(g_set.accent==i) gfx_circle(x,cy+164,16,theme.win_text); gfx_circle(x,cy+164,13,accent_palette[i]); }
        gfx_text(cx+20,cy+198,"Wallpaper",theme.win_text);
        for(int i=0;i<WALL_COUNT;i++){ wall_thumb(cx+20+i*122,cy+222,114,66,i,g_set.wallpaper==i); gfx_text_center(cx+20+i*122,cy+292,114,wall_names[i],theme.win_text); }
        gfx_text(cx+20,cy+330,"Window style",theme.win_text);
        toggle_btn(cx,cy,20,354,110,"Light",!g_set.dark); toggle_btn(cx,cy,140,354,110,"Dark",g_set.dark);
    } else if(s->tab==1){
        gfx_text(cx+20,cy+58,"Taskbar position",theme.win_text);
        toggle_btn(cx,cy,20,82,110,"Bottom",!g_set.taskbar_top); toggle_btn(cx,cy,140,82,110,"Top",g_set.taskbar_top);
        gfx_text(cx+20,cy+138,"Clock",theme.win_text);
        toggle_btn(cx,cy,20,162,110,"24-hour",g_set.clock24); toggle_btn(cx,cy,140,162,110,"12-hour",!g_set.clock24);
        gfx_text(cx+20,cy+218,"Desktop",theme.win_text); ui_checkbox(cx+20,cy+244,g_set.show_icons,"Show icons on the desktop"); ui_checkbox(cx+20,cy+274,g_set.widget,"Show the big clock on the desktop");
        gfx_text(cx+20,cy+330,"Changes apply instantly and are saved to /etc/losa/settings.conf",theme.muted);
    } else {
        ksnprintf(l,sizeof l,"Losa OS %s (%s) - kernel %s",sys_version(),LOSA_CODENAME,LOSA_VERSION); gfx_text(cx+20,cy+58,l,theme.win_text);
        gfx_text(cx+20,cy+82,repo_source_note(),theme.muted);
        gfx_text(cx+20,cy+118,"System updates",theme.win_text);
        if(!s->nup) gfx_text(cx+20,cy+144,"Up to date. Update files (losa-update-<version>.tar) go in /var/lib/losa/updates.",theme.muted);
        for(int i=0;i<s->nup;i++){
            int y=cy+144+i*42; gfx_rrect(cx+20,y,cw-40,36,8,theme.bar);
            ksnprintf(l,sizeof l,"Version %s   (%s)",s->up[i].version,s->up[i].file); gfx_text(cx+34,y+10,l,theme.win_text);
            ui_button(cx+cw-130,y+4,96,28,"Install",mx,my);
        }
        ui_button(cx+20,cy+ch-52,140,32,"Check again",mx,my);
        gfx_text(cx+176,cy+ch-44,s->msg,theme.muted);
    }
}
static void s_mouse(Window *w,int lx,int ly,int b,int ev){
    SetUi *s=w->data; (void)b; if(ev!=MOUSE_DOWN) return; bool changed=false;
    if(ly<44){ for(int i=0;i<3;i++) if(in_rect(lx,ly,14+i*128,8,120,32)) s->tab=i; return; }
    if(s->tab==0){
        for(int i=0;i<THEME_COUNT;i++) if(in_rect(lx,ly,20+i*112,80,104,32)){ theme_set(i); changed=true; }
        if(in_rect(lx,ly,19,149,30,30)){ g_set.accent=-1; theme_apply(); changed=true; }
        for(int i=0;i<ACCENT_COUNT;i++) if(in_rect(lx,ly,84+i*44-16,148,32,32)){ g_set.accent=i; theme_apply(); changed=true; }
        for(int i=0;i<WALL_COUNT;i++) if(in_rect(lx,ly,20+i*122,222,114,66)){ g_set.wallpaper=i; theme_apply(); changed=true; }
        if(in_rect(lx,ly,20,354,110,32)){ g_set.dark=0; theme_apply(); changed=true; }
        if(in_rect(lx,ly,140,354,110,32)){ g_set.dark=1; theme_apply(); changed=true; }
    } else if(s->tab==1){
        if(in_rect(lx,ly,20,82,110,32)){ g_set.taskbar_top=0; changed=true; } if(in_rect(lx,ly,140,82,110,32)){ g_set.taskbar_top=1; changed=true; }
        if(in_rect(lx,ly,20,162,110,32)){ g_set.clock24=1; changed=true; } if(in_rect(lx,ly,140,162,110,32)){ g_set.clock24=0; changed=true; }
        if(in_rect(lx,ly,20,244,300,20)){ g_set.show_icons=!g_set.show_icons; changed=true; }
        if(in_rect(lx,ly,20,274,320,20)){ g_set.widget=!g_set.widget; changed=true; }
    } else {
        int ch=w->h-TITLE_H-2, cw=w->w-2;
        if(in_rect(lx,ly,20,ch-52,140,32)){ s->nup=sys_updates(s->up,8); strlcpy_(s->msg,"Checked.",sizeof s->msg); }
        for(int i=0;i<s->nup;i++) if(in_rect(lx,ly,cw-130,144+i*42+4,96,28)){
            char m[110]; sys_apply(s->up[i].file,m,sizeof m); strlcpy_(s->msg,m,sizeof s->msg); s->nup=sys_updates(s->up,8); theme_apply(); break; }
    }
    if(changed) settings_save();
}
static void s_close(Window *w){ kfree(w->data); }
Window *app_settings(void){
    Window *w=wm_create_i("settings","Settings",660,470); if(!w) return 0;
    SetUi *s=kzalloc(sizeof *s); s->nup=sys_updates(s->up,8);
    w->data=s; w->fixed=true; w->draw=s_draw; w->on_mouse=s_mouse; w->on_close=s_close; return w;
}
