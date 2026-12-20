/* PCI bus enumeration (configuration mechanism #1) */
#include "drivers.h"
#define MAXDEV 64
static PciDev devs[MAXDEV]; static int ndev;
static uint32_t rd(int b,int s,int f,int off){ outl(0xCF8,0x80000000u|(b<<16)|(s<<11)|(f<<8)|(off&0xFC)); return inl(0xCFC); }
void pci_scan(void){
    ndev=0;
    for(int b=0;b<256;b++) for(int s=0;s<32;s++){
        uint32_t id=rd(b,s,0,0); if((id&0xFFFF)==0xFFFF) continue;
        int nf = (rd(b,s,0,0x0C)>>16&0x80) ? 8 : 1;
        for(int f=0;f<nf && ndev<MAXDEV;f++){
            id=rd(b,s,f,0); if((id&0xFFFF)==0xFFFF) continue;
            uint32_t cl=rd(b,s,f,8);
            devs[ndev++]=(PciDev){ (uint8_t)b,(uint8_t)s,(uint8_t)f,(uint8_t)(cl>>24),(uint8_t)(cl>>16),(uint8_t)(cl>>8),(uint16_t)id,(uint16_t)(id>>16) };
        }
    }
    kprintf("pci: %d devices\n",ndev);
}
int pci_count(void){ return ndev; }
const PciDev *pci_get(int i){ return (i>=0&&i<ndev)?&devs[i]:0; }
const char *pci_class_name(uint8_t c, uint8_t s){
    switch(c){
    case 0: return "Unclassified"; case 1: return s==1?"IDE controller":s==6?"SATA controller":s==8?"NVMe controller":"Storage";
    case 2: return "Network controller"; case 3: return "Display controller"; case 4: return "Multimedia";
    case 5: return "Memory controller"; case 6: return s==0?"Host bridge":s==1?"ISA bridge":s==4?"PCI bridge":"Bridge";
    case 7: return "Communication"; case 8: return "System peripheral"; case 9: return "Input device";
    case 12: return s==3?"USB controller":"Serial bus"; case 13: return "Wireless controller"; default: return "Other";
    }
}
