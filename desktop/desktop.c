/* Losa OS - desktop shell: wallpaper, icons, taskbar, start menu, cursor, main loop */
#include "desktop.h"
#include "fs.h"

#define TB_H 44
typedef struct { char id[56], label[32], icon[40]; bool pinned; } Entry;
static Entry ent[48]; static int nent, apps_sig=-1;
static bool menu_open, install_mode;
static char menu_q[24]; static int menu_qn;
static int icon_sel=-1; static uint64_t icon_click_tick; static int icon_click_idx=-1;
static const char *months[12]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};

static int tb_y(void){ return g_set.taskbar_top ? 0 : gfx_h-TB_H; }
static void apply_work_area(void){
    if(install_mode){ wm_work_y=0; wm_work_h=gfx_h; return; }
    wm_work_y = g_set.taskbar_top ? TB_H : 0; wm_work_h = gfx_h-TB_H;
}

/* ---------- app registry ---------- */
static void add_entry(const char *id,const char *label,const char *icon,bool pinned){
    if(nent>=48) return;
    Entry *e=&ent[nent++]; strlcpy_(e->id,id,sizeof e->id); strlcpy_(e->label,label,sizeof e->label); strlcpy_(e->icon,icon,sizeof e->icon); e->pinned=pinned;
}
static int count_apps(void){ FsNode *d=fs_find("/apps"); int n=0; if(d) for(FsNode *c=d->child;c;c=c->next) n++; return n; }
static void build_entries(void){
    nent=0;
    add_entry("files","Files","files",true); add_entry("terminal","Terminal","terminal",true); add_entry("notepad","Notepad","notepad",true);
    add_entry("store","App Store","store",true); add_entry("settings","Settings","settings",true);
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
    static const struct { const char *id, *title; } single[]={ {"store","App Store"},{"online","Online"},{"about","About Losa OS"},{"settings","Settings"} };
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
    if(w) wm_focus(w); else if(strncmp(id,"las:",4)) wm_msgbox("Losa OS","That app could not be started.");
}

/* ---------- start menu geometry ---------- */
#define MCOLS 4
#define TILE_W 100
#define TILE_H 90
static int match_idx[48], nmatch;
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

/* ---------- drawing ---------- */
static void draw_label_shadow(int x,int y,const char *s,Color c){ gfx_text(x+1,y+1,s,RGB(0,0,0)); gfx_text(x,y,s,c); }
static void draw_icons(void){
    if(install_mode||!g_set.show_icons) return;
    int rows=(wm_work_h-20)/96; if(rows<1) rows=1, rows=1; int n=0;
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
    gfx_text(40,y+14,"Losa",RGB(255,255,255));
    int x=116;
    for(int i=0;i<wm_count()&&x<gfx_w-190;i++){
        Window *w=wm_at(i); bool foc=(w==wm_focused());
        gfx_rrect(x,y+6,172,32,7,foc?gfx_blend(theme.panel,theme.accent,110):RGB(46,50,64));
        if(foc) gfx_rect(x+10,y+36,152,2,theme.accent);
        gfx_icon(w->icon[0]?w->icon:"app:?",x+8,y+12,20);
        gfx_clip(x+34,y+6,132,32); gfx_text(x+34,y+14,w->title,w->minimized?RGB(140,146,166):theme.panel_text); gfx_noclip();
        x+=178;
    }
    DateTime d; rtc_read(&d); char t[24], dt[24];
    if(g_set.clock24) ksnprintf(t,sizeof t,"%02d:%02d",d.hour,d.min);
    else ksnprintf(t,sizeof t,"%d:%02d %s",d.hour%12?d.hour%12:12,d.min,d.hour<12?"AM":"PM");
    ksnprintf(dt,sizeof dt,"%d %s",d.day,months[(d.month+11)%12]);
    int tw=gfx_text_w(t), dw=gfx_text_w(dt); int w=(tw>dw?tw:dw)+24;
    gfx_text(gfx_w-w/2-tw/2-0,y+4,t,theme.panel_text); gfx_text(gfx_w-w/2-dw/2,y+22,dt,RGB(150,156,176));
    char *dummy=0; (void)dummy;
}
static void draw_menu(void){
    refresh_entries(); filter_entries();
    int x,y,w,h; menu_rect(&x,&y,&w,&h);
    gfx_shadow(x,y,w,h); gfx_rrect(x,y,w,h,14,theme.accent_dark); gfx_rrect(x+1,y+1,w-2,h-2,13,RGB(26,29,40));
    /* search */
    gfx_rrect(x+12,y+12,w-24,32,8,RGB(40,44,60));
    if(menu_qn) gfx_text(x+24,y+20,menu_q,RGB(255,255,255)); else gfx_text(x+24,y+20,"Type to search apps...",RGB(130,136,156));
    if((timer_ticks()/50)&1) gfx_rect(x+24+menu_qn*CW,y+19,2,18,RGB(255,255,255));
    int mx=mouse_x(), my=mouse_y(); int rows=5;
    for(int k=0;k<nmatch&&k<MCOLS*rows;k++){
        int tx=x+12+(k%MCOLS)*TILE_W, ty=y+54+(k/MCOLS)*TILE_H;
        if(in_rect(mx,my,tx,ty,TILE_W,TILE_H)) gfx_rrect(tx+2,ty+2,TILE_W-4,TILE_H-4,10,RGB(50,56,78));
        Entry *e=&ent[match_idx[k]]; gfx_icon(e->icon,tx+TILE_W/2-24,ty+8,48);
        char lab[14]; strlcpy_(lab,e->label,sizeof lab); gfx_text_center(tx,ty+62,TILE_W,lab,RGB(230,233,242));
    }
    if(!nmatch) gfx_text_center(x,y+90,w,"No apps match.",RGB(150,156,176));
    int fy=y+h-52; gfx_rect(x+14,fy-2,w-28,1,RGB(54,58,76));
    gfx_circle(x+34,fy+24,14,theme.accent); gfx_text(x+29,fy+16,"L",RGB(255,255,255)); gfx_text(x+56,fy+16,"losa",RGB(230,233,242));
    bool h1=in_rect(mx,my,x+w-206,fy+8,92,32), h2=in_rect(mx,my,x+w-104,fy+8,92,32);
    gfx_rrect(x+w-206,fy+8,92,32,8,h1?RGB(70,78,108):RGB(48,52,70)); gfx_text_center(x+w-206,fy+16,92,"Restart",RGB(236,239,246));
    gfx_rrect(x+w-104,fy+8,92,32,8,h2?RGB(200,70,70):RGB(150,56,56)); gfx_text_center(x+w-104,fy+16,92,"Shut down",RGB(255,255,255));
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
static void render(void){
    gfx_noclip(); gfx_wallpaper_draw(); refresh_entries(); draw_icons(); wm_draw_all();
    if(!install_mode){ draw_taskbar(); if(menu_open) draw_menu(); }
    draw_cursor(); gfx_present();
}

/* ---------- input ---------- */
static void menu_run(const char *id){
    if(!strcmp(id,"restart")) power_reboot(); else if(!strcmp(id,"shutdown")) power_off(); else app_launch(id);
}
static void close_menu(void){ menu_open=false; menu_qn=0; menu_q[0]=0; }
static bool taskbar_click(int x,int y){
    int ty=tb_y();
    if(menu_open){
        int mx,my,mw,mh; menu_rect(&mx,&my,&mw,&mh);
        if(in_rect(x,y,mx,my,mw,mh)){
            int fy=my+mh-52;
            if(in_rect(x,y,mx+mw-206,fy+8,92,32)) menu_run("restart");
            else if(in_rect(x,y,mx+mw-104,fy+8,92,32)) menu_run("shutdown");
            else for(int k=0;k<nmatch&&k<MCOLS*5;k++){
                int tx=mx+12+(k%MCOLS)*TILE_W, tyy=my+54+(k/MCOLS)*TILE_H;
                if(in_rect(x,y,tx,tyy,TILE_W,TILE_H)){ char id[56]; strlcpy_(id,ent[match_idx[k]].id,sizeof id); close_menu(); menu_run(id); break; }
            }
            return true;
        }
    }
    if(!in_rect(x,y,0,ty,gfx_w,TB_H)){ if(menu_open) close_menu(); return false; }
    if(in_rect(x,y,8,ty+6,96,32)){ if(menu_open) close_menu(); else { menu_open=true; refresh_entries(); } return true; }
    if(menu_open) close_menu();
    int bx=116;
    for(int i=0;i<wm_count()&&bx<gfx_w-190;i++,bx+=178) if(in_rect(x,y,bx,ty+6,172,32)){
        Window *w=wm_at(i); if(w==wm_focused()) w->minimized=true; else wm_focus(w); return true; }
    return true;
}
static void handle_mouse(const InputEvent *e){
    static int prev; int ev=MOUSE_MOVE; bool l=e->buttons&1, pl=prev&1;
    if(l&&!pl) ev=MOUSE_DOWN; else if(!l&&pl) ev=MOUSE_UP;
    prev=e->buttons;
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

void desktop_run(bool install){
    install_mode=install; apply_work_area(); build_entries();
    if(install){ Window *w=app_installer(); if(w) wm_focus(w); }
    else { Window *n=app_notepad("/home/losa/Welcome.txt"); if(n){ n->x=300; n->y=wm_work_y+70; wm_focus(n); } }
    uint64_t last_render=0, last_tick=0; int last_tb=g_set.taskbar_top;
    for(;;){
        InputEvent e;
        while(input_pop(&e)){
            if(e.type==EV_MOUSE){ handle_mouse(&e); wm_dirty(); }
            else if(e.type==EV_KEY){ if(menu_open) menu_key(e.key); else wm_key(e.key,e.mods); wm_dirty(); }
        }
        if(last_tb!=g_set.taskbar_top){ last_tb=g_set.taskbar_top; int oy=wm_work_y; apply_work_area();
            for(int i=0;i<wm_count();i++){ Window *w=wm_at(i); w->y+=wm_work_y-oy; if(w->maximized){ w->y=wm_work_y; w->h=wm_work_h; } } }
        uint64_t now=timer_ticks();
        if(now-last_tick>=5){ last_tick=now; wm_tick(); }
        wm_reap();
        if(wm_take_dirty() || now-last_render>=25){ render(); last_render=now; }
        cli(); if(!input_pending()) { __asm__ volatile("sti; hlt"); } else sti();
    }
}
