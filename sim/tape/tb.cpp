// NEXTC64 tape bench: the C64 with the tape player, fed as the firmware
// feeds it (a byte whenever the FIFO has room, a few a millisecond).
//   tb roms-folder file.tap frames
// LOAD and RUN are typed, PLAY pressed; SPACE is held when FOUND shows.
#include "Vtb_tape.h"
#include "verilated.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
static uint16_t ram[1<<21];
static void load(const std::string&f,int at){FILE*h=fopen(f.c_str(),"rb");if(!h){printf("no %s\n",f.c_str());exit(1);}int c;while((c=fgetc(h))!=EOF){uint16_t&w=ram[at>>1];w=(at&1)?(w&0xFF)|(c<<8):(w&0xFF00)|c;at++;}fclose(h);}
static int peek(int a){return ((a&1)?ram[a>>1]>>8:ram[a>>1])&0xFF;}
static void poke(int a,int v){uint16_t&w=ram[a>>1];w=(a&1)?(w&0xFF)|(v<<8):(w&0xFF00)|v;}
static void type(const char*s){int n=0;for(;*s;s++)poke(0x277+n++,(uint8_t)*s);poke(0xC6,n);}
static std::string line(int r){std::string s;for(int q=0;q<40;q++){int b=peek(0x400+r*40+q)&0x7F;s+=b==0?'@':b<27?'A'+b-1:b>=32&&b<64?b:'.';}return s;}
static void screen(){for(int r=0;r<25;r++){std::string s=line(r);if(s.find_first_not_of(' ')!=std::string::npos)printf("  |%s|\n",s.c_str());}}
static bool ready(){int r=peek(0xD6);return r>0&&line(r-1).compare(0,6,"READY.")==0&&peek(0xC6)==0;}
static bool shown(const char*t){for(int r=0;r<25;r++)if(line(r).compare(0,strlen(t),t)==0)return true;return false;}
int main(int n,char**v){
  setvbuf(stdout,0,_IOLBF,0);
  std::string d=v[1];int frames=atoi(v[3]);
  for(int i=0;i<32768;i++)ram[i]=(i&32)?0xFFFF:0;
  load(d+"/std_C64.bin",0x10000);load(d+"/chargen.bin",0x14000);
  std::vector<uint8_t> tap;{FILE*h=fopen(v[2],"rb");int c;while((c=fgetc(h))!=EOF)tap.push_back(c);fclose(h);}
  tap.push_back(0x40);tap.push_back(0x40);
  auto*t=new Vtb_tape;t->reset=1;t->keys=0;t->play=0;t->new_tape=1;t->version=tap[12];
  long c=0,bad=0,errs=0;int f=0,vs=0,step=0,motor=-1;uint32_t pa=0;uint16_t pd=0;size_t pos=0;int minroom=4096;
  while(f<frames&&step<4){
    t->sram_din=ram[t->sram_a];
    t->clk_sys=1;t->eval();
    if(!t->sram_we_n&&(t->sram_a!=pa||t->sram_dout!=pd||t->sram_drive!=0xFFFF||!t->sram_oe_n))bad++;
    t->clk_sys=0;t->eval();
    if(!t->sram_we_n){uint16_t&w=ram[t->sram_a];if(!t->sram_ub_n)w=(w&0xFF)|(t->sram_dout&0xFF00);if(!t->sram_lb_n)w=(w&0xFF00)|(t->sram_dout&0xFF);if(!t->sram_oe_n)bad++;if(t->sram_drive!=0xFFFF)bad++;}
    pa=t->sram_a;pd=t->sram_dout;
    c++;if(c==200)t->new_tape=0;if(c==6000)t->reset=0;
    // the firmware's part: a byte every 100 clocks while there is room
    t->put_wr=0;
    if(c>400&&c%100==0&&pos<tap.size()&&t->room>0){t->put=tap[pos++];t->put_wr=1;}
    if(t->play&&pos>4096&&t->room<minroom)minroom=t->room;
    if(t->err&&t->play&&pos<tap.size())errs++;
    if(t->motor!=motor){motor=t->motor;printf("frame %d: tape motor %s (%zu of %zu bytes handed over, room %d)\n",f,motor?"on":"off",pos,tap.size(),t->room);}
    if(t->vsync&&!vs){f++;
      switch(step){
        case 0: if(f>=130&&ready()){printf("frame %d: LOAD, RUN typed, PLAY pressed\n",f);type("LOAD\rRUN\r");t->play=1;step++;}break;
        case 1: if(shown("FOUND")){printf("frame %d: FOUND on the screen, SPACE held\n",f);t->keys=1ull<<60;step++;}break;
        case 2: if(shown("LOADING")){t->keys=0;printf("frame %d: LOADING\n",f);step++;}break;
        case 3: if(shown("TAPE OK")&&ready()){printf("frame %d: the program has run\n",f);step++;}break;
      }
    }
    vs=t->vsync;
  }
  screen();
  printf("%d frames; SRAM rules broken: %ld; the player short of a byte: %ld clocks; bytes handed over %zu of %zu\n",f,bad,errs,pos,tap.size());
}
