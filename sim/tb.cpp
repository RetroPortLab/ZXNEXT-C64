// NEXTC64 simulation: roms folder, frames, ntsc 0/1, output .ppm, text to type
// (\r is Return). Prints the frame's size and the clocks a line and a frame.
#include "Vc64_machine.h"
#include "verilated.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <cmath>
static uint16_t ram[1<<21];
static void load(const std::string&f,int at){FILE*h=fopen(f.c_str(),"rb");if(!h){printf("no %s\n",f.c_str());exit(1);}int c;while((c=fgetc(h))!=EOF){uint16_t&w=ram[at>>1];w=(at&1)?(w&0xFF)|(c<<8):(w&0xFF00)|c;at++;}fclose(h);}
int main(int n,char**v){
  std::string d=v[1];int frames=atoi(v[2]),ntsc=atoi(v[3]);std::string type=n>5?v[5]:"";
  for(int i=0;i<32768;i++)ram[i]=(i&32)?0xFFFF:0;             // as a C64's RAM comes up
  load(d+"/std_C64.bin",0x10000);load(d+"/chargen.bin",0x14000);
  std::map<char,int> k={{'a',0x1c},{'b',0x32},{'c',0x21},{'d',0x23},{'e',0x24},{'f',0x2b},{'g',0x34},{'h',0x33},{'i',0x43},{'j',0x3b},{'k',0x42},{'l',0x4b},{'m',0x3a},{'n',0x31},{'o',0x44},{'p',0x4d},{'q',0x15},{'r',0x2d},{'s',0x1b},{'t',0x2c},{'u',0x3c},{'v',0x2a},{'w',0x1d},{'x',0x22},{'y',0x35},{'z',0x1a},{'0',0x45},{'1',0x16},{'2',0x1e},{'3',0x26},{'4',0x25},{'5',0x2e},{'6',0x36},{'7',0x3d},{'8',0x3e},{'9',0x46},{' ',0x29},{',',0x41},{'\r',0x5a}};
  auto*t=new Vc64_machine;t->reset=1;t->ntsc=ntsc;t->iec_data_i=t->iec_clk_i=1;t->cass_sense=t->cass_read=1;t->sid_digifix=1;t->joy_a=t->joy_b=0;
  t->vic_variant=0;
  std::vector<uint8_t> pic(520*320*3);
  int x=0,y=0,f=0,ph=0,vs=0,ln=0;long lc=0,fc=0,lastl=0,lastf=0;std::map<long,int>lh;long c=0,lines=0;int typed=0,down=0;long bad=0,hreq=0,hok=0;uint16_t want=0;int pw=1;uint32_t pa=0;uint16_t pd=0;
  double smin=0,smax=0;
  uint32_t seed=1;
  while(f<frames){
    // rising edge
    t->sram_din=ram[t->sram_a];
    t->clk_sys=1;t->eval();
    // SRAM: nothing may move while WE is low
    if(!t->sram_we_n&&(t->sram_a!=pa||t->sram_dout!=pd))bad++;
    t->clk_sys=0;t->eval();
    if(!t->sram_we_n){uint16_t&w=ram[t->sram_a];if(!t->sram_ub_n)w=(w&0xFF)|(t->sram_dout&0xFF00);if(!t->sram_lb_n)w=(w&0xFF00)|(t->sram_dout&0xFF);if(!t->sram_oe_n)bad++;}
    pa=t->sram_a;pd=t->sram_dout;
    // the host port, always busy, up in the cartridge's space: write, read back
    if(t->host_ack){if(!t->host_we){hreq++;if(t->host_q==want)hok++;}t->host_req=0;}
    else if(!t->host_req&&c>2000){if(!t->host_we||hreq+hok==0&&0){t->host_we=1;seed=seed*1103515245+12345;t->host_a=0x80000+((seed>>8)&0x7FFFF);want=t->host_d=seed>>3;t->host_be=3;}else t->host_we=0;t->host_req=1;}
    c++;if(c==4000)t->reset=0;
    lc++;fc++;
    if(t->hsync&&!ph){if(f>2)lh[lc]++;lc=0;x=0;y++;ln++;}
    ph=t->hsync;
    if(t->vsync&&!vs){lastf=fc;lines=ln;fc=0;ln=0;y=0;f++;
      if(f>=140&&typed<(int)type.size()*2&&(f&1)){char ch=type[typed/2];if(ch=='~')ch='\r';int code=k.count(ch)?k[ch]:0x29;bool dn=!(typed&1);t->ps2_key=((t->ps2_key^0x400)&0x400)|(dn?0x200:0)|code;typed++;}}
    vs=t->vsync;
    if((c&3)==0&&f==frames-1){if(x<520&&y<320){uint8_t*p=&pic[(y*520+x)*3];p[0]=t->r;p[1]=t->g;p[2]=t->b;}x++;}
    double a=(int)(t->audio_l<<14)>>14;if(f>150){if(a<smin)smin=a;if(a>smax)smax=a;}
  }
  FILE*h=fopen(v[4],"wb");fprintf(h,"P6 520 320 255\n");fwrite(pic.data(),1,pic.size(),h);fclose(h);
  printf("%s: %ld lines, %ld clocks a frame; clocks a line:",ntsc?"NTSC":"PAL",lines,lastf);for(auto&p:lh)printf(" %ld (x%d)",p.first,p.second);
  printf("\nSRAM rules broken: %ld; host port reads %ld, right %ld (%.1f accesses/us)\naudio %.0f..%.0f\nscreen:\n",bad,hreq,hok,2.0*hreq/(c/32.0),smin,smax);
  for(int r=0;r<25;r++){for(int q=0;q<40;q++){int a=0x400+r*40+q;int b=((a&1)?ram[a>>1]>>8:ram[a>>1])&0x7F;putchar(b==0?'@':b<27?'A'+b-1:b>=32&&b<64?b:'.');}putchar('\n');}
}
