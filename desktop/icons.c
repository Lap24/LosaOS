/* Losa OS - vector-style icons drawn with primitives (any size) */
#include "ui.h"

static Color hash_color(const char *s){
    unsigned h=5381; for(;*s;s++) h=h*33+(unsigned char)*s;
    static const Color pal[8]={ RGB(226,98,98),RGB(232,150,60),RGB(88,170,100),RGB(60,160,190),RGB(86,120,220),RGB(150,100,220),RGB(220,100,160),RGB(110,130,150) };
    return pal[h%8];
}
void gfx_icon(const char *id,int x,int y,int s){
    #define P(v) ((v)*s/48)
    #define IS(n) (!strcmp(id,n))
    int r=P(11); if(r<3) r=3; Color w=RGB(255,255,255);
    if(IS("files")){
        gfx_rrect(x,y,s,s,r,RGB(236,170,40)); gfx_rrect(x+P(8),y+P(11),P(16),P(10),P(3),RGB(200,130,20));
        gfx_rrect(x+P(7),y+P(16),P(34),P(24),P(4),RGB(255,214,104)); gfx_rect(x+P(7),y+P(20),P(34),P(2)+1,RGB(255,232,160));
    } else if(IS("terminal")){
        gfx_rrect(x,y,s,s,r,RGB(34,38,50)); int t=P(3)>1?P(3):2;
        gfx_line(x+P(12),y+P(15),x+P(22),y+P(24),t,RGB(110,230,140)); gfx_line(x+P(22),y+P(24),x+P(12),y+P(33),t,RGB(110,230,140));
        gfx_rect(x+P(26),y+P(32),P(11),t,w);
    } else if(IS("notepad")){
        gfx_rrect(x,y,s,s,r,RGB(76,158,232)); gfx_rrect(x+P(11),y+P(8),P(26),P(33),P(3),w);
        for(int i=0;i<4;i++) gfx_rect(x+P(15),y+P(15)+i*P(6),P(18),P(2)+1,RGB(150,170,200));
    } else if(IS("store")){
        gfx_rrect(x,y,s,s,r,RGB(70,184,110)); gfx_rrect(x+P(11),y+P(18),P(26),P(21),P(4),w);
        gfx_frame(x+P(17),y+P(9),P(14),P(14),w); gfx_frame(x+P(18),y+P(10),P(12),P(12),w);
        gfx_circle(x+P(20),y+P(28),P(2)+1,RGB(70,184,110)); gfx_circle(x+P(28),y+P(28),P(2)+1,RGB(70,184,110));
    } else if(IS("calc")){
        gfx_rrect(x,y,s,s,r,RGB(214,108,86)); gfx_rrect(x+P(10),y+P(8),P(28),P(10),P(2),w);
        for(int i=0;i<3;i++) for(int j=0;j<3;j++) gfx_rrect(x+P(10)+i*P(10),y+P(22)+j*P(8),P(8),P(6),P(1),RGB(255,230,224));
    } else if(IS("snake")){
        gfx_rrect(x,y,s,s,r,RGB(96,180,80)); int t=P(6)>2?P(6):3; Color d=RGB(28,84,40);
        gfx_line(x+P(11),y+P(34),x+P(11),y+P(18),t,d); gfx_line(x+P(11),y+P(18),x+P(26),y+P(18),t,d); gfx_line(x+P(26),y+P(18),x+P(26),y+P(32),t,d); gfx_line(x+P(26),y+P(32),x+P(38),y+P(32),t,d);
        gfx_circle(x+P(38),y+P(32),P(4)+1,RGB(240,240,120));
    } else if(IS("online")){
        gfx_rrect(x,y,s,s,r,RGB(104,96,214)); gfx_circle(x+s/2,y+s/2,P(15),w); gfx_circle(x+s/2,y+s/2,P(13),RGB(104,96,214));
        gfx_rect(x+s/2-P(13),y+s/2,P(26),P(2)+1,w); gfx_rect(x+s/2,y+s/2-P(13),P(2)+1,P(26),w);
        gfx_line(x+P(14),y+P(17),x+P(34),y+P(17),1,w); gfx_line(x+P(14),y+P(31),x+P(34),y+P(31),1,w);
    } else if(IS("settings")){
        gfx_rrect(x,y,s,s,r,RGB(120,128,152)); int cx=x+s/2, cy=y+s/2;
        for(int i=0;i<4;i++){ int dx=(i&1)?0:(i?P(13):-P(13)), dy=(i&1)?(i==1?-P(13):P(13)):0; gfx_rect(cx+dx-P(3),cy+dy-P(3),P(6),P(6),w); }
        gfx_line(cx-P(10),cy-P(10),cx+P(10),cy+P(10),P(5),w); gfx_line(cx-P(10),cy+P(10),cx+P(10),cy-P(10),P(5),w);
        gfx_circle(cx,cy,P(11),w); gfx_circle(cx,cy,P(5),RGB(120,128,152));
    } else if(IS("about")){
        gfx_rrect(x,y,s,s,r,RGB(70,130,210)); gfx_circle(x+s/2,y+s/2,P(15),w);
        gfx_circle(x+s/2,y+P(15),P(2)+1,RGB(70,130,210)); gfx_rect(x+s/2-P(2),y+P(21),P(4),P(13),RGB(70,130,210));
    } else if(IS("taskmgr")){
        gfx_rrect(x,y,s,s,r,RGB(60,70,96)); int bw=P(6)>2?P(6):3;
        gfx_rect(x+P(10),y+P(26),bw,P(12),RGB(120,220,150)); gfx_rect(x+P(19),y+P(18),bw,P(20),RGB(120,220,150)); gfx_rect(x+P(28),y+P(22),bw,P(16),RGB(120,220,150)); gfx_rect(x+P(37),y+P(10),bw,P(28),RGB(250,200,90));
    } else if(IS("clock")){
        gfx_rrect(x,y,s,s,r,RGB(236,100,110)); gfx_circle(x+s/2,y+s/2,P(16),w); int t=P(3)>1?P(3):2;
        gfx_line(x+s/2,y+s/2,x+s/2,y+P(14),t,RGB(40,44,60)); gfx_line(x+s/2,y+s/2,x+P(33),y+P(28),t,RGB(40,44,60));
    } else if(IS("viewer")){
        gfx_rrect(x,y,s,s,r,RGB(90,150,230)); gfx_rrect(x+P(8),y+P(10),P(32),P(28),P(3),w); gfx_rect(x+P(10),y+P(12),P(28),P(24),RGB(130,200,250));
        gfx_circle(x+P(32),y+P(19),P(3)+1,RGB(255,230,120)); gfx_rect(x+P(10),y+P(30),P(28),P(6),RGB(80,170,110));
    } else if(IS("installer")){
        gfx_rrect(x,y,s,s,r,theme.accent); int t=P(5)>2?P(5):3;
        gfx_line(x+s/2,y+P(10),x+s/2,y+P(31),t,w); gfx_line(x+s/2-P(9),y+P(23),x+s/2,y+P(32),t,w); gfx_line(x+s/2+P(9),y+P(23),x+s/2,y+P(32),t,w);
        gfx_rect(x+P(11),y+P(37),P(26),t,w);
    } else if(!strncmp(id,"app:",4)){
        Color c=hash_color(id+4); gfx_rrect(x,y,s,s,r,c); gfx_rrect(x+1,y+1,s-2,P(18),r,gfx_blend(c,w,40));
        char ch[2]={ id[4]?id[4]:'A',0 }; if(ch[0]>='a'&&ch[0]<='z') ch[0]-=32;
        if(s>=36) gfx_text_big(x+(s-gfx_text_big_w(ch))/2,y+(s-36)/2,ch,w); else gfx_text_bold(x+(s-gfx_text_bold_w(ch))/2,y+(s-16)/2,ch,w);
    } else { gfx_rrect(x,y,s,s,r,RGB(110,120,140)); gfx_circle(x+s/2,y+s/2,P(10),w); }
    #undef P
    #undef IS
}
