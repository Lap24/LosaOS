/* Losa OS - desktop shell: wallpaper, widget, icons, taskbar, start menu, quick panel (calendar), context menu,
 * notifications, lock screen, screenshots, main loop */
#include "desktop.h"
#include "fs.h"

#define TB_H 44
typedef struct { char id[56], label[32], icon[40]; bool pinned; } Entry;
static Entry ent[56]; static int nent, apps_sig=-1;
static bool menu_open, install_mode, locked, shot_pending, qp_open;
static char menu_q[24]; static int menu_qn;
static int icon_sel=-1; static uint64_t icon_click_tick; static int icon_click_idx=-1;
static int cal_y, cal_m;
static const char *months[12]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
static const char *monthf[12]={"January","February","March","April","May","June","July","August","September","October","November","December"};
static const char *dayf[7]={"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};

static int tb_y(void){ return g_set.taskbar_top ? 0 : gfx_h-TB_H; }
static void apply_work_area(void){
    if(install_mode){ wm_work_y=0; wm_work_h=gfx_h; return; }
    wm_work_y = g_set.taskbar_top ? TB_H : 0; wm_work_h = gfx_h-TB_H;
}
static int dow(int y,int m,int d){ static const int t[12]={0,3,2,5,0,3,5,1,4,6,2,4}; if(m<3) y--; return (y+y/4-y/100+y/400+t[m-1]+d)%7; }
static int mdays(int y,int m){ static const int n[12]={31,28,31,30,31,30,31,31,30,31,30,31}; return m==2&&((y%4==0&&y%100)||y%400==0)?29:n[m-1]; }

/* ---------- notifications ---------- */
typedef struct { char text[90]; uint64_t until; } Toast; static Toast toasts[4]; static int ntoast;
void wm_toast(const char *t){
    if(ntoast==4){ for(int i=1;i<4;i++) toasts[i-1]=toasts[i]; ntoast=3; }
    strlcpy_(toasts[ntoast].text,t,sizeof toasts[0].text); toasts[ntoast].until=timer_ticks()+380; ntoast++; wm_dirty();
}
static void draw_toasts(void){
    uint64_t now=timer_ticks(); int k=0;
    for(int i=0;i<ntoast;){ if(toasts[i].until<now){ for(int j=i+1;j<ntoast;j++) toasts[j-1]=toasts[j]; ntoast--; continue; } i++; }
    for(int i=ntoast-1;i>=0;i--,k++){
        int w=gfx_text_w(toasts[i].text)+52; int x=gfx_w-w-16; int y= g_set.taskbar_top ? TB_H+14+k*58 : gfx_h-TB_H-66-k*58;
        gfx_shadow(x,y,w,48); gfx_rrect(x,y,w,48,10,theme.accent_dark); gfx_rrect(x+1,y+1,w-2,46,9,RGB(30,33,46));
        gfx_circle(x+24,y+24,7,theme.accent); gfx_text(x+42,y+15,toasts[i].text,RGB(236,239,246));
    }
}

/* ---------- app registry ---------- */
static void add_entry(const char *id,const char *label,const char *icon,bool pinned){
    if(nent>=56) return;
    Entry *e=&ent[nent++]; strlcpy_(e->id,id,sizeof e->id); strlcpy_(e->label,label,sizeof e->label); strlcpy_(e->icon,icon,sizeof e->icon); e->pinned=pinned;
}
static int count_apps(void){ FsNode *d=fs_find("/apps"); int n=0; if(d) for(FsNode *c=d->child;c;c=c->next) n++; return n; }
static void build_entries(void){
    nent=0;
    add_entry("files","Files","files",true); add_entry("terminal","Terminal","terminal",true); add_entry("notepad","Notepad","notepad",true);
    add_entry("store","App Store","store",true); add_entry("settings","Settings","settings",true);
    add_entry("taskmgr","Task Manager","taskmgr",false); add_entry("clock","Clock","clock",false);
    add_entry("calc","Calculator","calc",false); add_entry("snake","Snake","snake",false); add_entry("online","Online","online",false); add_entry("about","About","about",false);
    FsNode *d=fs_find("/apps");
    if(d) for(FsNode *c=d->child;c;c=c->next){
        size_t l=strlen(c->name); if(c->dir||l<5||strcmp(c->name+l-4,".las")) continue;
        char path[80],name[32],icon[40]; ksnprintf(path,sizeof path,"las:/apps/%s",c->name);
        if(!las_meta(path+4,name,sizeof name)){ strlcpy_(name,c->name,sizeof name); name[l-4<31?l-4:31]=0; }
        ksnprintf(icon,sizeof icon,"app:%s",name); add_entry(path,name,icon,true);
    }
    apps_sig=count_apps();
}
static void refresh_entries(void){ if(apps_sig!=count_apps()) build_entries(); }

void app_launch(const char *id){
    static const struct { const char *id, *title; } single[]={ {"store","App Store"},{"online","Online"},{"about","About Losa OS"},{"settings","Settings"},{"taskmgr","Task Manager"},{"clock","Clock"} };
    for(unsigned i=0;i<sizeof single/sizeof single[0];i++) if(!strcmp(id,single[i].id))
        for(int k=0;k<wm_count();k++) if(!strcmp(wm_at(k)->title,single[i].title)){ wm_focus(wm_at(k)); return; }
    Window *w=0;
    if(!strncmp(id,"las:",4)) w=app_script(id+4);
    else if(!strcmp(id,"terminal")) w=app_terminal();
    else if(!strcmp(id,"notepad")) w=app_notepad(0);
    else if(!strcmp(id,"files")) w=app_files();
    else if(!strcmp(id,"store")) w=app_store();
    else if(!strcmp(id,"calc")) w=app_calc();
    else if(!strcmp(id,"snake")) w=app_snake();
    else if(!strcmp(id,"about")) w=app_about();
    else if(!strcmp(id,"online")) w=app_online();
    else if(!strcmp(id,"settings")) w=app_settings();
    else if(!strcmp(id,"taskmgr")) w=app_taskmgr();
    else if(!strcmp(id,"clock")) w=app_clock();
    if(w) wm_focus(w); else if(strncmp(id,"las:",4)) wm_msgbox("Losa OS","That app could not be started.");
}

/* ---------- shared actions ---------- */
static void next_wallpaper(void){ g_set.wallpaper=(g_set.wallpaper+1)%WALL_COUNT; theme_apply(); settings_save(); }
static void toggle_dark(void){ g_set.dark=!g_set.dark; theme_apply(); settings_save(); }
static void run_action(const char *id){
    if(!strcmp(id,"wallpaper")) next_wallpaper(); else if(!strcmp(id,"darkmode")) toggle_dark();
    else if(!strcmp(id,"screenshot")) shot_pending=true; else if(!strcmp(id,"lock")) locked=true; else app_launch(id);
}

/* ---------- context menu ---------- */
static struct { bool open; int x,y; } pop;
static const char *pop_label[6]={"Open Terminal","Open Files","Change wallpaper","Light / Dark mode","Take screenshot","Settings"};
static const char *pop_id[6]={"terminal","files","wallpaper","darkmode","screenshot","settings"};
#define POP_W 214
#define POP_ROW 32
static void popup_open(int x,int y){ pop.open=true; pop.x=x+POP_W>gfx_w?gfx_w-POP_W-4:x; pop.y=y+6*POP_ROW+12>gfx_h?gfx_h-6*POP_ROW-16:y; }
static void draw_popup(void){
    int x=pop.x,y=pop.y,h=6*POP_ROW+12; gfx_shadow(x,y,POP_W,h); gfx_rrect(x,y,POP_W,h,10,theme.accent_dark); gfx_rrect(x+1,y+1,POP_W-2,h-2,9,RGB(30,33,46));
    for(int i=0;i<6;i++){ int ry=y+6+i*POP_ROW; if(in_rect(mouse_x(),mouse_y(),x+4,ry,POP_W-8,POP_ROW)) gfx_rrect(x+4,ry,POP_W-8,POP_ROW,7,RGB(52,58,80)); gfx_text(x+18,ry+8,pop_label[i],RGB(232,235,244)); }
}
static bool popup_click(int mx,int my){
    int x=pop.x,y=pop.y,h=6*POP_ROW+12; pop.open=false;
    if(!in_rect(mx,my,x,y,POP_W,h)) return false;
    int i=(my-y-6)/POP_ROW; if(i>=0&&i<6) run_action(pop_id[i]); return true;
}

/* ---------- quick panel (clock click): date, calendar, toggles ---------- */
#define QP_W 348
#define QP_H 470
static void qp_rect(int *x,int *y){ *x=gfx_w-QP_W-8; *y=g_set.taskbar_top?TB_H+6:gfx_h-TB_H-6-QP_H; }
static void draw_qp(void){
    int x,y; qp_rect(&x,&y); DateTime d; rtc_read(&d); char t[32],l[64];
    gfx_shadow(x,y,QP_W,QP_H); gfx_rrect(x,y,QP_W,QP_H,14,theme.accent_dark); gfx_rrect(x+1,y+1,QP_W-2,QP_H-2,13,RGB(26,29,40));
    if(g_set.clock24) ksnprintf(t,sizeof t,"%02d:%02d",d.hour,d.min); else ksnprintf(t,sizeof t,"%d:%02d %s",d.hour%12?d.hour%12:12,d.min,d.hour<12?"AM":"PM");
    gfx_text_big(x+22,y+14,t,RGB(240,243,250));
    ksnprintf(l,sizeof l,"%s, %d %s %d",dayf[dow(d.year,d.month,d.day)],d.day,monthf[(d.month+11)%12],d.year); gfx_text(x+22,y+54,l,RGB(160,168,190));
    if(!cal_y){ cal_y=d.year; cal_m=d.month; }
    int mx=mouse_x(),my=mouse_y(); ksnprintf(l,sizeof l,"%s %d",monthf[(cal_m+11)%12],cal_y); gfx_text_bold(x+22,y+92,l,RGB(236,239,246));
    gfx_rrect(x+QP_W-84,y+86,32,28,7,in_rect(mx,my,x+QP_W-84,y+86,32,28)?RGB(60,66,90):RGB(44,48,66)); gfx_text(x+QP_W-72,y+91,"<",RGB(236,239,246));
    gfx_rrect(x+QP_W-46,y+86,32,28,7,in_rect(mx,my,x+QP_W-46,y+86,32,28)?RGB(60,66,90):RGB(44,48,66)); gfx_text(x+QP_W-34,y+91,">",RGB(236,239,246));
    static const char *wd[7]={"Su","Mo","Tu","We","Th","Fr","Sa"};
    for(int i=0;i<7;i++) gfx_text_center(x+14+i*46,y+126,46,wd[i],RGB(130,138,162));
    int first=dow(cal_y,cal_m,1), nd=mdays(cal_y,cal_m);
    for(int day=1;day<=nd;day++){
        int cell=first+day-1, cx=x+14+(cell%7)*46, cy=y+150+(cell/7)*34; bool today=(day==d.day&&cal_m==d.month&&cal_y==d.year);
        if(today) gfx_rrect(cx+5,cy,36,30,15,theme.accent);
        ksnprintf(l,sizeof l,"%d",day); gfx_text_center(cx,cy+6,46,l,today?RGB(255,255,255):RGB(214,218,232));
    }
    static const char *lab[3]={"Dark mode","Wallpaper","Settings"};
    for(int i=0;i<3;i++){ int bx=x+16+i*108, by=y+QP_H-58; bool on=(i==0&&g_set.dark);
        gfx_rrect(bx,by,100,38,10,on?theme.accent:(in_rect(mx,my,bx,by,100,38)?RGB(60,66,90):RGB(44,48,66))); gfx_text_center(bx,by+10,100,lab[i],RGB(240,243,250)); }
}
static bool qp_click(int mx,int my){
    int x,y; qp_rect(&x,&y); if(!in_rect(mx,my,x,y,QP_W,QP_H)){ qp_open=false; return false; }
    if(in_rect(mx,my,x+QP_W-84,y+86,32,28)){ if(--cal_m<1){ cal_m=12; cal_y--; } }
    else if(in_rect(mx,my,x+QP_W-46,y+86,32,28)){ if(++cal_m>12){ cal_m=1; cal_y++; } }
    for(int i=0;i<3;i++) if(in_rect(mx,my,x+16+i*108,y+QP_H-58,100,38)){ if(i==0) toggle_dark(); else if(i==1) next_wallpaper(); else { qp_open=false; app_launch("settings"); } }
    return true;
}

/* ---------- start menu ---------- */
#define MCOLS 4
#define TILE_W 100
#define TILE_H 90
static int match_idx[56], nmatch;
static void filter_entries(void){
    nmatch=0;
    for(int i=0;i<nent;i++){
        if(menu_qn){ char a[32],b[24]; int k=0; for(;ent[i].label[k]&&k<31;k++){ char c=ent[i].label[k]; a[k]=(c>='A'&&c<='Z')?c+32:c; } a[k]=0;
            for(k=0;k<menu_qn;k++){ char c=menu_q[k]; b[k]=(c>='A'&&c<='Z')?c+32:c; } b[k]=0;
            bool ok=false; for(int s=0;a[s]&&!ok;s++) if(!strncmp(a+s,b,(size_t)menu_qn)) ok=true; if(!ok) continue; }
        match_idx[nmatch++]=i;
    }
}
static void menu_rect(int *x,int *y,int *w,int *h){
    int rows=(nmatch+MCOLS-1)/MCOLS; if(rows<1) rows=1; if(rows>5) rows=5;
    *w=MCOLS*TILE_W+24; *h=58+rows*TILE_H+60; *x=8;
    *y = g_set.taskbar_top ? TB_H+6 : gfx_h-TB_H-6-*h;
}
static void footer_buttons(int x,int w,int fy,int *lx,int *rx,int *sx){ *sx=x+w-104; *rx=*sx-92; *lx=*rx-76; (void)fy; }

/* ---------- drawing ---------- */
static void draw_label_shadow(int x,int y,const char *s,Color c){ gfx_text(x+1,y+1,s,RGB(0,0,0)); gfx_text(x,y,s,c); }
static void draw_widget(void){
    if(install_mode||!g_set.widget) return;
    DateTime d; rtc_read(&d); char t[16],l[48];
    if(g_set.clock24) ksnprintf(t,sizeof t,"%02d:%02d",d.hour,d.min); else ksnprintf(t,sizeof t,"%d:%02d",d.hour%12?d.hour%12:12,d.min);
    int w=gfx_text_huge_w(t); int x=gfx_w-w-48, y=wm_work_y+14;
    gfx_text_huge(x+2,y+2,t,gfx_blend(theme.desk_top,RGB(0,0,0),150)); gfx_text_huge(x,y,t,RGB(238,242,250));
    ksnprintf(l,sizeof l,"%s, %d %s",dayf[dow(d.year,d.month,d.day)],d.day,monthf[(d.month+11)%12]);
    gfx_text_head(gfx_w-gfx_text_head_w(l)-48+1,y+89,l,gfx_blend(theme.desk_top,RGB(0,0,0),150)); gfx_text_head(gfx_w-gfx_text_head_w(l)-48,y+88,l,RGB(226,231,244));
}
static void draw_icons(void){
    if(install_mode||!g_set.show_icons) return;
    int rows=(wm_work_h-20)/96; if(rows<1) rows=1; int n=0;
    for(int i=0;i<nent;i++){ if(!ent[i].pinned) continue;
        int col=n/rows, row=n%rows; int x=20+col*96, y=wm_work_y+14+row*96;
        if(i==icon_sel) gfx_rrect_a(x-8,y-6,80,88,8,RGB(255,255,255),60);
        gfx_icon(ent[i].icon,x+4,y,48);
        char lab[16]; strlcpy_(lab,ent[i].label,sizeof lab); int lw=gfx_text_w(lab);
        draw_label_shadow(x+28-lw/2,y+54,lab,RGB(255,255,255)); n++; }
}
static int icon_at(int mx,int my){
    int rows=(wm_work_h-20)/96; if(rows<1) rows=1; int n=0;
    for(int i=0;i<nent;i++){ if(!ent[i].pinned) continue;
        int col=n/rows, row=n%rows; int x=20+col*96, y=wm_work_y+14+row*96;
        if(in_rect(mx,my,x-8,y-6,80,88)) return i; n++; }
    return -1;
}
static void draw_taskbar(void){
    int y=tb_y();
    gfx_rect_a(0,y,gfx_w,TB_H,theme.panel,236);
    gfx_rect(0,g_set.taskbar_top?y+TB_H-1:y,gfx_w,1,theme.accent);
    gfx_rrect(8,y+6,96,32,9,menu_open?theme.accent_dark:theme.accent);
    gfx_circle(26,y+22,7,RGB(255,255,255)); gfx_circle(26,y+22,4,menu_open?theme.accent_dark:theme.accent);
    gfx_text_bold(40,y+13,"Losa",RGB(255,255,255));
    int x=116;
    for(int i=0;i<wm_count()&&x<gfx_w-200;i++){
        Window *w=wm_at(i); bool foc=(w==wm_focused());
        gfx_rrect(x,y+6,172,32,7,foc?gfx_blend(theme.panel,theme.accent,110):RGB(46,50,64));
        if(foc) gfx_rect(x+10,y+36,152,2,theme.accent);
        gfx_icon(w->icon[0]?w->icon:"app:?",x+8,y+12,20);
        gfx_clip(x+34,y+6,132,32); gfx_text(x+34,y+13,w->title,w->minimized?RGB(140,146,166):theme.panel_text); gfx_noclip();
        x+=178;
    }
    DateTime d; rtc_read(&d); char t[24], dt[24];
    if(g_set.clock24) ksnprintf(t,sizeof t,"%02d:%02d",d.hour,d.min);
    else ksnprintf(t,sizeof t,"%d:%02d %s",d.hour%12?d.hour%12:12,d.min,d.hour<12?"AM":"PM");
    ksnprintf(dt,sizeof dt,"%d %s",d.day,months[(d.month+11)%12]);
    int tw=gfx_text_bold_w(t), dw=gfx_text_small_w(dt); int w=(tw>dw?tw:dw)+28;
    if(qp_open) gfx_rrect(gfx_w-w-6,y+4,w,36,8,RGB(52,58,80));
    gfx_text_bold(gfx_w-w/2-6-tw/2,y+4,t,theme.panel_text); gfx_text_small(gfx_w-w/2-6-dw/2,y+23,dt,RGB(150,156,176));
}
static void draw_menu(void){
    refresh_entries(); filter_entries();
    int x,y,w,h; menu_rect(&x,&y,&w,&h);
    gfx_shadow(x,y,w,h); gfx_rrect(x,y,w,h,14,theme.accent_dark); gfx_rrect(x+1,y+1,w-2,h-2,13,RGB(26,29,40));
    gfx_rrect(x+12,y+12,w-24,32,8,RGB(40,44,60));
    if(menu_qn) gfx_text(x+24,y+19,menu_q,RGB(255,255,255)); else gfx_text(x+24,y+19,"Type to search apps...",RGB(130,136,156));
    if((timer_ticks()/50)&1) gfx_rect(x+24+gfx_text_w(menu_q),y+18,2,18,RGB(255,255,255));
    int mx=mouse_x(), my=mouse_y(); int rows=5;
    for(int k=0;k<nmatch&&k<MCOLS*rows;k++){
        int tx=x+12+(k%MCOLS)*TILE_W, ty=y+54+(k/MCOLS)*TILE_H;
        if(in_rect(mx,my,tx,ty,TILE_W,TILE_H)) gfx_rrect(tx+2,ty+2,TILE_W-4,TILE_H-4,10,RGB(50,56,78));
        Entry *e=&ent[match_idx[k]]; gfx_icon(e->icon,tx+TILE_W/2-24,ty+8,48);
        char lab[16]; strlcpy_(lab,e->label,sizeof lab); gfx_text_center(tx,ty+62,TILE_W,lab,RGB(230,233,242));
    }
    if(!nmatch) gfx_text_center(x,y+90,w,"No apps match.",RGB(150,156,176));
    int fy=y+h-52; gfx_rect(x+14,fy-2,w-28,1,RGB(54,58,76));
    gfx_circle(x+34,fy+24,14,theme.accent); gfx_text_bold(x+29,fy+16,"L",RGB(255,255,255)); gfx_text(x+56,fy+16,"losa",RGB(230,233,242));
    int lx,rx,sx; footer_buttons(x,w,fy,&lx,&rx,&sx);
    bool h0=in_rect(mx,my,lx,fy+8,68,32), h1=in_rect(mx,my,rx,fy+8,84,32), h2=in_rect(mx,my,sx,fy+8,92,32);
    gfx_rrect(lx,fy+8,68,32,8,h0?RGB(70,78,108):RGB(48,52,70)); gfx_text_center(lx,fy+16,68,"Lock",RGB(236,239,246));
    gfx_rrect(rx,fy+8,84,32,8,h1?RGB(70,78,108):RGB(48,52,70)); gfx_text_center(rx,fy+16,84,"Restart",RGB(236,239,246));
    gfx_rrect(sx,fy+8,92,32,8,h2?RGB(200,70,70):RGB(150,56,56)); gfx_text_center(sx,fy+16,92,"Shut down",RGB(255,255,255));
}
static const char *cur[]={
"#           ","##          ","#.#         ","#..#        ","#...#       ","#....#      ","#.....#     ","#......#    ",
"#.......#   ","#........#  ","#.....#####","#..#..#     ","#.# #..#    ","##  #..#    ","#    #..#   ","     #..#   ","      ##    " };
static void draw_cursor(void){
    int mx=mouse_x(),my=mouse_y();
    for(int r=0;r<17;r++) for(int c=0;c<12&&cur[r][c];c++){
        if(cur[r][c]=='#') gfx_pixel(mx+c,my+r,RGB(0,0,0)); else if(cur[r][c]=='.') gfx_pixel(mx+c,my+r,RGB(255,255,255));
    }
}
static void draw_lock(void){
    DateTime d; rtc_read(&d); char t[16],l[64];
    gfx_rect_a(0,0,gfx_w,gfx_h,RGB(6,8,16),170);
    if(g_set.clock24) ksnprintf(t,sizeof t,"%02d:%02d",d.hour,d.min); else ksnprintf(t,sizeof t,"%d:%02d",d.hour%12?d.hour%12:12,d.min);
    gfx_text_huge((gfx_w-gfx_text_huge_w(t))/2,gfx_h/3-40,t,RGB(244,246,252));
    ksnprintf(l,sizeof l,"%s, %d %s",dayf[dow(d.year,d.month,d.day)],d.day,monthf[(d.month+11)%12]); gfx_text_head((gfx_w-gfx_text_head_w(l))/2,gfx_h/3+52,l,RGB(220,226,242));
    gfx_text_center(0,gfx_h-110,gfx_w,"Press any key or click to unlock",RGB(190,198,220));
}
static void render(void){
    gfx_noclip(); gfx_wallpaper_draw(); refresh_entries(); draw_widget(); draw_icons(); wm_draw_all();
    int sx,sy,sw,sh; if(wm_snap_preview(&sx,&sy,&sw,&sh)){ gfx_rrect_a(sx+6,sy+6,sw-12,sh-12,12,theme.accent,70); gfx_rrect_a(sx+6,sy+6,sw-12,2,1,theme.accent,200); }
    if(!install_mode) draw_taskbar();
    if(shot_pending){ shot_pending=false; char p[96]; wm_toast(gfx_save_screenshot(p,sizeof p)?"Screenshot saved to /home/losa/Pictures":"Screenshot failed"); }
    if(!install_mode){ if(menu_open) draw_menu(); if(qp_open) draw_qp(); }
    if(pop.open) draw_popup();
    draw_toasts();
    if(locked) draw_lock();
    draw_cursor(); gfx_present();
}

/* ---------- input ---------- */
static void menu_run(const char *id){
    if(!strcmp(id,"restart")) power_reboot(); else if(!strcmp(id,"shutdown")) power_off(); else run_action(id);
}
static void close_menu(void){ menu_open=false; menu_qn=0; menu_q[0]=0; }
static bool taskbar_click(int x,int y){
    int ty=tb_y();
    if(qp_open && qp_click(x,y)) return true;
    if(menu_open){
        int mx,my,mw,mh; menu_rect(&mx,&my,&mw,&mh);
        if(in_rect(x,y,mx,my,mw,mh)){
            int fy=my+mh-52, lx,rx,sx; footer_buttons(mx,mw,fy,&lx,&rx,&sx);
            if(in_rect(x,y,lx,fy+8,68,32)){ close_menu(); locked=true; }
            else if(in_rect(x,y,rx,fy+8,84,32)) menu_run("restart");
            else if(in_rect(x,y,sx,fy+8,92,32)) menu_run("shutdown");
            else for(int k=0;k<nmatch&&k<MCOLS*5;k++){
                int tx=mx+12+(k%MCOLS)*TILE_W, tyy=my+54+(k/MCOLS)*TILE_H;
                if(in_rect(x,y,tx,tyy,TILE_W,TILE_H)){ char id[56]; strlcpy_(id,ent[match_idx[k]].id,sizeof id); close_menu(); menu_run(id); break; }
            }
            return true;
        }
    }
    if(!in_rect(x,y,0,ty,gfx_w,TB_H)){ if(menu_open) close_menu(); return false; }
    if(x>=gfx_w-110){ if(menu_open) close_menu(); qp_open=!qp_open; return true; }
    if(in_rect(x,y,8,ty+6,96,32)){ qp_open=false; if(menu_open) close_menu(); else { menu_open=true; refresh_entries(); } return true; }
    if(menu_open) close_menu(); qp_open=false;
    int bx=116;
    for(int i=0;i<wm_count()&&bx<gfx_w-200;i++,bx+=178) if(in_rect(x,y,bx,ty+6,172,32)){
        Window *w=wm_at(i); if(w==wm_focused()) w->minimized=true; else wm_focus(w); return true; }
    return true;
}
static void handle_mouse(const InputEvent *e){
    static int prev; int ev=MOUSE_MOVE; bool l=e->buttons&1, pl=prev&1, r=e->buttons&2, pr=prev&2;
    if(l&&!pl) ev=MOUSE_DOWN; else if(!l&&pl) ev=MOUSE_UP;
    prev=e->buttons;
    if(locked){ if(ev==MOUSE_DOWN) locked=false; return; }
    if(pop.open && ev==MOUSE_DOWN){ if(popup_click(e->x,e->y)) return; }
    if(r&&!pr&&!install_mode){
        bool on_tb=in_rect(e->x,e->y,0,tb_y(),gfx_w,TB_H);
        if(!on_tb&&!wm_hit_any(e->x,e->y)){ close_menu(); qp_open=false; popup_open(e->x,e->y); return; }
    }
    if(!install_mode && ev==MOUSE_DOWN && taskbar_click(e->x,e->y)) return;
    if(wm_mouse(e->x,e->y,e->buttons,ev)) return;
    if(!install_mode && ev==MOUSE_DOWN){
        icon_sel=-1; int i=icon_at(e->x,e->y);
        if(i>=0&&g_set.show_icons){
            icon_sel=i; uint64_t now=timer_ticks();
            if(icon_click_idx==i && now-icon_click_tick<45){ char id[56]; strlcpy_(id,ent[i].id,sizeof id); icon_click_idx=-1; app_launch(id); }
            else { icon_click_idx=i; icon_click_tick=now; }
        }
    }
}
static void menu_key(int k){
    if(k==27){ close_menu(); return; }
    if(k=='\n'){ filter_entries(); if(nmatch){ char id[56]; strlcpy_(id,ent[match_idx[0]].id,sizeof id); close_menu(); menu_run(id); } return; }
    if(k=='\b'){ if(menu_qn) menu_q[--menu_qn]=0; return; }
    if(k>=32&&k<127&&menu_qn<20){ menu_q[menu_qn++]=(char)k; menu_q[menu_qn]=0; }
}
static void handle_key(const InputEvent *e){
    if(locked){ locked=false; return; }
    if(e->key==KEY_PRTSC){ shot_pending=true; return; }
    if(!install_mode){
        if(e->key=='\t' && (e->mods&MOD_ALT)){ wm_cycle(); return; }
        if((e->mods&MOD_CTRL)&&(e->mods&MOD_ALT)&&(e->key=='t'||e->key=='T')){ app_launch("terminal"); return; }
        if((e->mods&MOD_CTRL)&&(e->mods&MOD_ALT)&&(e->key=='l'||e->key=='L')){ locked=true; return; }
    }
    if(pop.open&&e->key==27){ pop.open=false; return; }
    if(qp_open&&e->key==27){ qp_open=false; return; }
    if(menu_open) menu_key(e->key); else wm_key(e->key,e->mods);
}

void desktop_run(bool install){
    install_mode=install; apply_work_area(); build_entries();
    if(install){ Window *w=app_installer(); if(w) wm_focus(w); }
    else { Window *n=app_notepad("/home/losa/Welcome.txt"); if(n){ n->x=300; n->y=wm_work_y+130; wm_focus(n); } wm_toast("Welcome to Losa OS 26.12.20 Dawn"); }
    uint64_t last_render=0, last_tick=0; int last_tb=g_set.taskbar_top;
    for(;;){
        InputEvent e;
        while(input_pop(&e)){
            if(e.type==EV_MOUSE) handle_mouse(&e); else if(e.type==EV_KEY) handle_key(&e);
            wm_dirty();
        }
        if(last_tb!=g_set.taskbar_top){ last_tb=g_set.taskbar_top; int oy=wm_work_y; apply_work_area();
            for(int i=0;i<wm_count();i++){ Window *w=wm_at(i); w->y+=wm_work_y-oy; if(w->maximized){ w->y=wm_work_y; w->h=wm_work_h; } } }
        uint64_t now=timer_ticks();
        if(now-last_tick>=5){ last_tick=now; if(!locked) wm_tick(); }
        wm_reap();
        if(wm_take_dirty() || now-last_render>=25){ render(); last_render=now; }
        cli(); if(!input_pending()) { __asm__ volatile("sti; hlt"); } else sti();
    }
}
