/* PS/2 keyboard, scancode set 1 (controller translation), US layout */
#include "ps2.h"
static const char base[58] = { 0,27,'1','2','3','4','5','6','7','8','9','0','-','=','\b','\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',0,
    'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\','z','x','c','v','b','n','m',',','.','/',0,'*',0,' ' };
static const char shft[58] = { 0,27,'!','@','#','$','%','^','&','*','(',')','_','+','\b','\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',0,
    'A','S','D','F','G','H','J','K','L',':','"','~',0,'|','Z','X','C','V','B','N','M','<','>','?',0,'*',0,' ' };
static int mods; static bool caps, e0;
void kbd_init(void){ mods=0; caps=false; e0=false; }
static void emit(int key){ InputEvent e={ .type=EV_KEY, .key=key, .mods=mods }; input_push(&e); }
void kbd_byte(uint8_t b){
    if(b==0xE0){ e0=true; return; }
    bool up=b&0x80; uint8_t c=b&0x7F; bool ext=e0; e0=false;
    if(c==0x2A||c==0x36){ if(up) mods&=~MOD_SHIFT; else mods|=MOD_SHIFT; return; }
    if(c==0x1D){ if(up) mods&=~MOD_CTRL; else mods|=MOD_CTRL; return; }
    if(c==0x38){ if(up) mods&=~MOD_ALT; else mods|=MOD_ALT; return; }
    if(up) return;
    if(c==0x3A){ caps=!caps; return; }
    if(ext){
        switch(c){
        case 0x48: emit(KEY_UP); break;   case 0x50: emit(KEY_DOWN); break;
        case 0x4B: emit(KEY_LEFT); break; case 0x4D: emit(KEY_RIGHT); break;
        case 0x47: emit(KEY_HOME); break; case 0x4F: emit(KEY_END); break;
        case 0x53: emit(KEY_DEL); break;  case 0x49: emit(KEY_PGUP); break;
        case 0x51: emit(KEY_PGDN); break; case 0x1C: emit('\n'); break;
        case 0x35: emit('/'); break;
        case 0x37: emit(KEY_PRTSC); break;
        }
        return;
    }
    if(c>=58) return;
    char ch = (mods&MOD_SHIFT) ? shft[c] : base[c];
    if(caps && ch>='a'&&ch<='z') ch-=32; else if(caps && ch>='A'&&ch<='Z' && (mods&MOD_SHIFT)) ch+=32;
    if(ch) emit((unsigned char)ch);
}
