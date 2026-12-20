/* Losa OS - graphical installer (boot entry "Install Losa OS", cmdline mode=install)
 *
 * Pages: Welcome -> Disk -> Account -> Packages -> Confirm -> Installing -> Done
 * Writes a protective MBR (partition type 0xDA at LBA 2048) and a LosaFS image containing the
 * whole root file system, /etc/hostname, /etc/losa-user and /var/lib/losa/installed.idk.
 * NOTE: it does not write boot code yet - see README "What is not finished".
 */
#include "ui.h"
#include "fs.h"
#include "pkg.h"

#define PART_LBA 2048
typedef struct __attribute__((packed)) { char path[112]; uint32_t size, start, flags, pad; } LfsEnt;      /* 128 bytes */
typedef struct __attribute__((packed)) { char magic[8]; uint32_t nfiles, table_sectors, data_start, total; char host[32], user[32], ver[16]; } LfsSuper;

enum { P_WELCOME, P_DISK, P_ACCOUNT, P_PKGS, P_CONFIRM, P_INSTALL, P_DONE, P_FAIL };
typedef struct {
    int page, cw, ch;
    int disk; char host[32], user[32]; int field;
    Package pk[PKG_MAX]; int npk; bool pick[PKG_MAX]; int psel, ptop;
    bool agree;
    /* install job */
    int stage; uint8_t *img; uint32_t img_sectors, written; AtaDisk *dk; char err[96]; int pct;
} Inst;

static const char *titles[]={"Welcome","Choose a disk","Your computer","Select software","Ready to install","Installing...","Installation finished","Installation failed"};

static void collect(FsNode *n, FsNode **list, int *cnt, int max){
    for(FsNode *c=n->child;c&&*cnt<max;c=c->next){ list[(*cnt)++]=c; if(c->dir) collect(c,list,cnt,max); }
}
static bool build_image(Inst *s){
    char sel[1024]; sel[0]=0;
    for(int i=0;i<s->npk;i++) if(s->pick[i]){ size_t l=strlen(sel); ksnprintf(sel+l,sizeof sel-l,"%s\n",s->pk[i].name); }
    fs_write("/var/lib/losa/installed.idk",sel,strlen(sel));
    fs_write("/etc/hostname",s->host,strlen(s->host)); fs_write("/etc/losa-user",s->user,strlen(s->user));
    static FsNode *list[512]; int n=0; collect(fs_root(),list,&n,512);
    uint32_t tsec=(uint32_t)((n+3)/4), data_start=1+tsec, sec=data_start;
    for(int i=0;i<n;i++) if(!list[i]->dir) sec+=(uint32_t)((list[i]->size+511)/512);
    s->img_sectors=sec; s->img=kzalloc((size_t)sec*512); if(!s->img) return false;
    LfsSuper *sb=(LfsSuper*)s->img; memcpy(sb->magic,"LOSAFS1",8); sb->nfiles=(uint32_t)n; sb->table_sectors=tsec; sb->data_start=data_start; sb->total=sec;
    strlcpy_(sb->host,s->host,sizeof sb->host); strlcpy_(sb->user,s->user,sizeof sb->user); strlcpy_(sb->ver,LOSA_VERSION,sizeof sb->ver);
    LfsEnt *t=(LfsEnt*)(s->img+512); uint32_t next=data_start;
    for(int i=0;i<n;i++){
        char p[112]; fs_path_of(list[i],p,sizeof p); strlcpy_(t[i].path,p,sizeof t[i].path);
        if(list[i]->dir){ t[i].flags=1; continue; }
        t[i].size=(uint32_t)list[i]->size; t[i].start=next;
        if(list[i]->size) memcpy(s->img+(size_t)next*512,list[i]->data,list[i]->size);
        next+=(uint32_t)((list[i]->size+511)/512);
    }
    return true;
}
static void fail(Inst *s,const char *m){ strlcpy_(s->err,m,sizeof s->err); s->page=P_FAIL; }

static void i_tick(Window *w){
    Inst *s=w->data; if(s->page!=P_INSTALL) return;
    wm_dirty();
    switch(s->stage){
    case 0:
        s->dk=ata_get(s->disk); if(!s->dk){ fail(s,"Disk disappeared."); return; }
        if(!build_image(s)){ fail(s,"Out of memory while building the image."); return; }
        if(s->dk->sectors < (uint64_t)PART_LBA+s->img_sectors+16){ fail(s,"The disk is too small for this installation."); return; }
        s->stage=1; s->pct=5; break;
    case 1: {
        uint8_t mbr[512]; memset(mbr,0,512);
        uint8_t *pe=mbr+446; pe[0]=0; pe[1]=0xFE; pe[2]=0xFF; pe[3]=0xFF; pe[4]=0xDA; pe[5]=0xFE; pe[6]=0xFF; pe[7]=0xFF;
        uint32_t st=PART_LBA, sz=s->img_sectors+16; memcpy(pe+8,&st,4); memcpy(pe+12,&sz,4); mbr[510]=0x55; mbr[511]=0xAA;
        if(!ata_write(s->dk,0,1,mbr)){ fail(s,"Writing the partition table failed."); return; }
        s->stage=2; s->pct=10; break; }
    case 2: {
        uint32_t n=s->img_sectors-s->written; if(n>64) n=64;
        if(!ata_write(s->dk,PART_LBA+s->written,n,s->img+(size_t)s->written*512)){ fail(s,"Disk write error."); return; }
        s->written+=n; s->pct=10+(int)((uint64_t)s->written*85/s->img_sectors);
        if(s->written>=s->img_sectors) s->stage=3; break; }
    case 3: {
        uint8_t chk[512]; if(!ata_read(s->dk,PART_LBA,1,chk)||memcmp(chk,"LOSAFS1",8)){ fail(s,"Verification failed."); return; }
        kfree(s->img); s->img=0; s->pct=100; s->page=P_DONE; break; }
    }
}

static bool valid_name(const char *n){ return n[0]!=0; }
static bool can_next(Inst *s){
    switch(s->page){
    case P_DISK: return ata_count()>0;
    case P_ACCOUNT: return valid_name(s->host)&&valid_name(s->user);
    case P_CONFIRM: return s->agree;
    default: return true;
    }
}
static void i_draw(Window *w,int cx,int cy,int cw,int ch){
    Inst *s=w->data; s->cw=cw; s->ch=ch; int mx=mouse_x(), my=mouse_y();
    gfx_gradient(cx,cy,cw,64,theme.accent,theme.accent_dark);
    gfx_text_big(cx+20,cy+16,"Install Losa OS",RGB(255,255,255));
    gfx_text(cx+cw-gfx_text_w(titles[s->page])-20,cy+24,titles[s->page],RGB(255,255,255));
    int x=cx+30, y=cy+84; char l[160];
    switch(s->page){
    case P_WELCOME:
        gfx_text(x,y,"Welcome! This wizard installs Losa OS onto a disk.",theme.win_text);
        gfx_text(x,y+40,"It will ERASE the partition table of the disk you choose next.",RGB(180,50,40));
        gfx_text(x,y+62,"Strongly recommended: run this inside a virtual machine (VMware,",theme.win_text);
        gfx_text(x,y+82,"VirtualBox, QEMU) with a blank virtual disk.",theme.win_text);
        gfx_text(x,y+124,"Press Next to continue.",theme.win_text); break;
    case P_DISK:
        if(!ata_count()){
            gfx_text(x,y,"No ATA/IDE disk found.",RGB(180,50,40));
            gfx_text(x,y+30,"In VMware / VirtualBox give the virtual disk an IDE controller;",theme.win_text);
            gfx_text(x,y+50,"in QEMU the default disk already works. SATA/NVMe: not supported yet.",theme.win_text);
        } else {
            gfx_text(x,y,"Select the disk to install to:",theme.win_text);
            for(int i=0;i<ata_count();i++){
                AtaDisk *d=ata_get(i); int ry=y+30+i*34;
                gfx_rect(x,ry,cw-60,30,i==s->disk?theme.sel:theme.field); gfx_frame(x,ry,cw-60,30,theme.border);
                ksnprintf(l,sizeof l,"Disk %d   %lu MiB   %s",i,(unsigned long)(d->sectors/2048),d->model); gfx_text(x+10,ry+7,l,theme.win_text);
            }
        } break;
    case P_ACCOUNT:
        gfx_text(x,y,"Computer name:",theme.win_text); ui_field(x,y+22,300,s->host,s->field==0);
        gfx_text(x,y+66,"User name:",theme.win_text);     ui_field(x,y+88,300,s->user,s->field==1);
        gfx_text(x,y+130,"Click a box or press Tab to switch. Letters, digits, - _ .",theme.muted); break;
    case P_PKGS: {
        gfx_text(x,y-14,"Tick the software to install (Space toggles, arrows scroll):",theme.win_text);
        int rows=(ch-64-60-30)/24;
        if(s->psel<s->ptop) s->ptop=s->psel; if(s->psel>=s->ptop+rows) s->ptop=s->psel-rows+1;
        for(int i=s->ptop;i<s->npk&&i<s->ptop+rows;i++){
            int ry=y+8+(i-s->ptop)*24; if(i==s->psel) gfx_rect(x-6,ry-2,cw-48,24,theme.sel);
            ui_checkbox(x,ry,s->pick[i],s->pk[i].name);
            gfx_text(x+190,ry,s->pk[i].desc,theme.muted);
        } break; }
    case P_CONFIRM: {
        AtaDisk *d=ata_get(s->disk); int cnt=0; for(int i=0;i<s->npk;i++) if(s->pick[i]) cnt++;
        ksnprintf(l,sizeof l,"Disk:      %s (%lu MiB)",d?d->model:"?",d?(unsigned long)(d->sectors/2048):0ul); gfx_text(x,y,l,theme.win_text);
        ksnprintf(l,sizeof l,"Computer:  %s     User: %s",s->host,s->user); gfx_text(x,y+24,l,theme.win_text);
        ksnprintf(l,sizeof l,"Software:  %d packages",cnt); gfx_text(x,y+48,l,theme.win_text);
        ui_checkbox(x,y+100,s->agree,"I understand this overwrites the partition table of the disk above.");
        break; }
    case P_INSTALL:
        gfx_text(x,y,"Installing Losa OS - please wait.",theme.win_text);
        gfx_rect(x,y+40,cw-60,26,theme.field); gfx_frame(x,y+40,cw-60,26,theme.border);
        gfx_rect(x+2,y+42,(cw-64)*s->pct/100,22,theme.accent);
        ksnprintf(l,sizeof l,"%d%%",s->pct); gfx_text(x+(cw-60)/2-16,y+46,l,s->pct>50?RGB(255,255,255):theme.win_text); break;
    case P_DONE:
        gfx_text(x,y,"Losa OS files and package list were written to the disk.",theme.win_text);
        gfx_text(x,y+30,"Boot code is not installed yet in this version, so the disk is not",RGB(180,110,30));
        gfx_text(x,y+50,"bootable on its own - see README, section \"What is not finished\".",RGB(180,110,30));
        gfx_text(x,y+90,"Click Reboot to return to the boot menu.",theme.win_text); break;
    case P_FAIL: gfx_text(x,y,s->err,RGB(180,50,40)); break;
    }
    int by=cy+ch-52; gfx_rect(cx,by-8,cw,1,theme.border);
    if(s->page>P_WELCOME && s->page<P_INSTALL) ui_button(cx+cw-220,by,96,34,"Back",mx,my);
    if(s->page<P_CONFIRM) ui_button(cx+cw-116,by,96,34,"Next",mx,my);
    else if(s->page==P_CONFIRM) ui_button(cx+cw-116,by,96,34,"Install",mx,my);
    else if(s->page>=P_DONE) ui_button(cx+cw-116,by,96,34,s->page==P_DONE?"Reboot":"Retry",mx,my);
    if(s->page<P_CONFIRM && !can_next(s)) gfx_rect(cx+cw-116,by,96,34,gfx_blend(theme.win_bg,RGB(120,120,120),120));
}
static void go_next(Inst *s){
    if(!can_next(s)) return;
    if(s->page==P_CONFIRM){ s->page=P_INSTALL; s->stage=0; s->written=0; s->pct=0; return; }
    if(s->page==P_DONE) power_reboot();
    if(s->page==P_FAIL){ s->page=P_WELCOME; return; }
    s->page++;
}
static void i_mouse(Window *w,int lx,int ly,int b,int ev){
    Inst *s=w->data; (void)b; if(ev!=MOUSE_DOWN) return;
    int by=s->ch-52;
    if(in_rect(lx,ly,s->cw-116,by,96,34) && s->page!=P_INSTALL){ go_next(s); return; }
    if(in_rect(lx,ly,s->cw-220,by,96,34) && s->page>P_WELCOME && s->page<P_INSTALL){ s->page--; return; }
    int x=30,y=84;
    if(s->page==P_DISK) for(int i=0;i<ata_count();i++) if(in_rect(lx,ly,x,y+30+i*34,s->cw-60,30)) s->disk=i;
    if(s->page==P_ACCOUNT){ if(in_rect(lx,ly,x,y+22,300,24)) s->field=0; if(in_rect(lx,ly,x,y+88,300,24)) s->field=1; }
    if(s->page==P_CONFIRM && in_rect(lx,ly,x,y+100,400,16)) s->agree=!s->agree;
    if(s->page==P_PKGS){
        int i=s->ptop+(ly-(y+8))/24; if(ly>=y+8 && i>=0 && i<s->npk){ s->psel=i; if(!s->pk[i].required && lx<x+190) s->pick[i]=!s->pick[i]; }
    }
}
static void i_key(Window *w,int k,int m){
    Inst *s=w->data; (void)m;
    if(s->page==P_ACCOUNT){
        char *f=s->field?s->user:s->host; size_t l=strlen(f);
        if(k=='\t') s->field^=1; else if(k=='\n') { if(s->field==0) s->field=1; else go_next(s); }
        else if(k=='\b'&&l) f[l-1]=0;
        else if(l<31 && ((k>='a'&&k<='z')||(k>='A'&&k<='Z')||(k>='0'&&k<='9')||k=='-'||k=='_'||k=='.')){ f[l]=(char)k; f[l+1]=0; }
    } else if(s->page==P_PKGS){
        if(k==KEY_UP&&s->psel>0) s->psel--; else if(k==KEY_DOWN&&s->psel<s->npk-1) s->psel++;
        else if(k==' '&&!s->pk[s->psel].required) s->pick[s->psel]=!s->pick[s->psel]; else if(k=='\n') go_next(s);
    } else if(s->page==P_DISK){
        if(k==KEY_UP&&s->disk>0) s->disk--; else if(k==KEY_DOWN&&s->disk<ata_count()-1) s->disk++; else if(k=='\n') go_next(s);
    } else if(s->page==P_CONFIRM){ if(k==' ') s->agree=!s->agree; else if(k=='\n') go_next(s); }
    else if(s->page!=P_INSTALL && k=='\n') go_next(s);
}
static void i_close(Window *w){ Inst *s=w->data; kfree(s->img); kfree(s); }
Window *app_installer(void){
    Window *w=wm_create_i("installer","Losa OS Setup",760,540); if(!w) return 0;
    Inst *s=kzalloc(sizeof *s); strlcpy_(s->host,"losa-pc",sizeof s->host); strlcpy_(s->user,"losa",sizeof s->user);
    s->npk=pkg_load("/etc/packages.idk",s->pk,PKG_MAX);
    for(int i=0;i<s->npk;i++) s->pick[i]=s->pk[i].is_default;
    w->x=(gfx_w-w->w)/2; w->y=(gfx_h-w->h)/2; if(w->y<0) w->y=0;
    w->data=s; w->fixed=true; w->draw=i_draw; w->on_mouse=i_mouse; w->on_key=i_key; w->on_tick=i_tick; w->on_close=i_close; return w;
}
