// NEXTC64 cartridge bench: the C64 alone with a .crt put in the SRAM and
// described to the core by the firmware's own code (fw/crt.c).
//   tb roms-folder file.crt|geo|none frames
// Prints the first bytes of the screen's memory and the screen.  With "geo"
// it waits for BASIC and tries the GeoRAM with POKE and PEEK.
#include "Vc64_machine.h"
#include "verilated.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../../fw/crt.h"
static uint16_t ram[1<<21];
static std::vector<uint8_t> file;
static uint32_t mem_at;
struct Reg { int which; uint32_t v; };
static std::vector<Reg> regs;
extern "C" {
int crt_file_read(uint32_t off,uint8_t*b,unsigned n){if(off+n>file.size())return 0;memcpy(b,&file[off],n);return 1;}
void crt_mem_at(uint32_t w){mem_at=w;}
void crt_mem_put(uint16_t w){ram[mem_at++]=w;}
void crt_reg(int which,uint32_t v){regs.push_back({which,v});}
}
static void load(const std::string&f,int at){FILE*h=fopen(f.c_str(),"rb");if(!h){printf("no %s\n",f.c_str());exit(1);}int c;while((c=fgetc(h))!=EOF){uint16_t&w=ram[at>>1];w=(at&1)?(w&0xFF)|(c<<8):(w&0xFF00)|c;at++;}fclose(h);}
static int peek(int a){return ((a&1)?ram[a>>1]>>8:ram[a>>1])&0xFF;}
static void poke(int a,int v){uint16_t&w=ram[a>>1];w=(a&1)?(w&0xFF)|(v<<8):(w&0xFF00)|v;}
static void type(const char*s){int n=0;for(;*s;s++)poke(0x277+n++,(uint8_t)*s);poke(0xC6,n);}
static std::string line(int r){std::string s;for(int q=0;q<40;q++){int b=peek(0x400+r*40+q)&0x7F;s+=b==0?'@':b<27?'A'+b-1:b>=32&&b<64?b:'.';}return s;}
static void screen(){for(int r=0;r<25;r++){std::string s=line(r);if(s.find_first_not_of(' ')!=std::string::npos)printf("  |%s|\n",s.c_str());}}
static bool ready(){int r=peek(0xD6);return r>0&&line(r-1).compare(0,6,"READY.")==0&&peek(0xC6)==0;}
int main(int n,char**v){
  setvbuf(stdout,0,_IOLBF,0);
  std::string d=v[1],what=v[2];int frames=atoi(v[3]);
  for(int i=0;i<32768;i++)ram[i]=(i&32)?0xFFFF:0;
  load(d+"/std_C64.bin",0x10000);load(d+"/chargen.bin",0x14000);
  int reu=what=="reu1"?1:what=="reu2"?2:0;
  int dmx=what=="digimax";int opl=what=="opl",rtc=what=="rtc";int omin=0,omax=0;
  if(what=="geo")crt_none(1);else if(what=="none"||reu||dmx||opl||rtc)crt_none(0);
  else{FILE*h=fopen(v[2],"rb");if(!h){printf("no file\n");return 1;}int c;while((c=fgetc(h))!=EOF)file.push_back(c);fclose(h);
    int r=crt_load(file.size());printf("crt_load: %d (type %d), %zu writes to the core's registers\n",r,crt_type(),regs.size());if(r){crt_none(0);}}
  auto*t=new Vc64_machine;t->user_pb_i=0xFF;t->user_flag2_n=1;t->reset=1;t->ntsc=0;t->iec_data_i=t->iec_clk_i=1;t->cass_sense=t->cass_read=1;t->sid_digifix=1;t->sid_filter=3;
  t->cart_id=255;t->cart_exrom=t->cart_game=1;t->reu_cfg=reu;t->digimax=dmx?1:0;t->opl_en=opl;
  if(rtc)t->rtc=1u<<20|1u<<19|0x03u<<14|0x45u<<7|0x10;   // 3:45:10 PM

  // for the REU: a routine at C000 that fills C100-C10F, stashes them at the REU's 012345 (1F2345 with 2 MB),
  // clears them, fetches them back, and keeps the REU's status at C200 and its address's top byte at C201
  static const uint8_t ml[]={
    0xA2,0x0F, 0x8A, 0x09,0xA0, 0x9D,0x00,0xC1, 0xCA, 0x10,0xF7,         // C000 fill
    0xA2,0x08, 0xBD,0x40,0xC0, 0x9D,0x02,0xDF, 0xCA, 0x10,0xF7,          // C00B the registers 2-10
    0xA9,0xB0, 0x8D,0x01,0xDF,                                           // C016 stash (now, addresses kept)
    0xA2,0x0F, 0xA9,0x00, 0x9D,0x00,0xC1, 0xCA, 0x10,0xFA,               // C01B clear
    0xA9,0xB1, 0x8D,0x01,0xDF,                                           // C025 fetch
    0xAD,0x00,0xDF, 0x8D,0x00,0xC2, 0xAD,0x06,0xDF, 0x8D,0x01,0xC2, 0x60 };  // C02A status, bank; RTS
  if(reu){for(unsigned i=0;i<sizeof ml;i++)poke(0xC000+i,ml[i]);
    const uint8_t tab[9]={0x00,0xC1, 0x45,0x23,(uint8_t)(reu==2?0x1F:0x01), 0x10,0x00, 0x00,0x00};for(int i=0;i<9;i++)poke(0xC040+i,tab[i]);}
  // for the OPL2: a routine at C000.  AdLib's own test (timers reset: status 00; timer 1 run out: C0), then a note.
  if(opl){
    static const uint8_t om[]={
      0xA2,0x00, 0x20,0x30,0xC0, 0xAD,0x60,0xDF, 0x8D,0x00,0xC2,          // C000 pairs 0-1 (timers reset), status -> C200
      0x20,0x30,0xC0, 0xA0,0x00, 0x88, 0xD0,0xFD, 0xAD,0x60,0xDF, 0x8D,0x01,0xC2,   // C00B pairs 2-3 (timer 1), wait, status -> C201
      0x20,0x30,0xC0,                                                      // C019 pairs 4-5 (timers reset)
      0x20,0x30,0xC0, 0x20,0x30,0xC0, 0x20,0x30,0xC0, 0x20,0x30,0xC0, 0x20,0x30,0xC0,   // C01C pairs 6-15: a note
      0x60 };
    static const uint8_t sub[]={                                           // C030: two (register, value) pairs from C100+X
      0xBD,0x00,0xC1, 0x8D,0x40,0xDF, 0xBD,0x01,0xC1, 0x8D,0x50,0xDF,
      0xBD,0x02,0xC1, 0x8D,0x40,0xDF, 0xBD,0x03,0xC1, 0x8D,0x50,0xDF, 0xE8,0xE8,0xE8,0xE8, 0x60 };
    static const uint8_t tab[]={ 4,0x60, 4,0x80,  2,0xFF, 4,0x21,  4,0x60, 4,0x80,
      0x20,0x01, 0x40,0x10, 0x60,0xF0, 0x80,0x77, 0xA0,0x98, 0x23,0x01, 0x43,0x00, 0x63,0xF0, 0x83,0x77, 0xB0,0x31 };
    for(unsigned i=0;i<sizeof om;i++)poke(0xC000+i,om[i]);
    for(unsigned i=0;i<sizeof sub;i++)poke(0xC030+i,sub[i]);
    for(unsigned i=0;i<sizeof tab;i++)poke(0xC100+i,tab[i]);
  }
  if(rtc){static const uint8_t rm[]={0xAD,0x0B,0xDC,0x8D,0x00,0xC2, 0xAD,0x0A,0xDC,0x8D,0x01,0xC2, 0xAD,0x09,0xDC,0x8D,0x02,0xC2, 0xAD,0x08,0xDC,0x8D,0x03,0xC2, 0x60};
    for(unsigned i=0;i<sizeof rm;i++)poke(0xC000+i,rm[i]);}
  long c=0,bad=0;int f=0,vs=0,step=0,wait=0;uint32_t pa=0;uint16_t pd=0;size_t ri=0;
  while(f<frames){
    t->sram_din=ram[t->sram_a];
    t->clk_sys=1;t->eval();
    if(!t->sram_we_n&&(t->sram_a!=pa||t->sram_dout!=pd||t->sram_drive!=0xFFFF||!t->sram_oe_n))bad++;
    t->clk_sys=0;t->eval();
    if(!t->sram_we_n&&getenv("DIAG")&&pa!=t->sram_a&&(t->sram_a>=0x8000||(t->sram_a>=0x6F00&&t->sram_a<0x7000)))printf("  write at word %06X (%04X) id %d\n",t->sram_a,t->sram_dout,t->cart_id);
    if(!t->sram_we_n){uint16_t&w=ram[t->sram_a];if(!t->sram_ub_n)w=(w&0xFF)|(t->sram_dout&0xFF00);if(!t->sram_lb_n)w=(w&0xFF00)|(t->sram_dout&0xFF);if(!t->sram_oe_n)bad++;if(t->sram_drive!=0xFFFF)bad++;}
    pa=t->sram_a;pd=t->sram_dout;
    c++;
    if(opl&&step>=2){int v=(int16_t)t->opl_snd;if(v<omin)omin=v;if(v>omax)omax=v;}
    // the core's part (next/c64next_core.sv): a register write every 8 clocks, in reset
    t->cart_loading=0;t->cart_bank_wr=0;
    if(c>100&&c%8==0&&ri<regs.size()){Reg r=regs[ri++];
      if(r.which==1){t->cart_id=r.v&255;t->cart_exrom=r.v>>8&1;t->cart_game=r.v>>9&1;t->cart_loading=r.v>>10&1;}
      else{t->cart_bank_num=r.v&255;t->cart_bank_addr=r.v>>8&255;t->cart_bank_hi=r.v>>16&1;t->cart_bank_16k=r.v>>17&1;t->cart_bank_wr=1;}}
    if(c==6000)t->reset=0;
    if(t->vsync&&!vs){f++;
      if(what=="geo"){ if(wait>0)wait--; else switch(step){
        // block 3 of the GeoRAM gets 77 at its byte 0, block 4 gets 99, and block 3 is read again
        case 0: if(f>=140&&ready()){type("POKE57342,3\r");step++;wait=8;}break;
        case 1: if(ready()){type("POKE56832,77\r");step++;wait=8;}break;
        case 2: if(ready()){type("POKE57342,4\r");step++;wait=8;}break;
        case 3: if(ready()){type("POKE56832,99\r");step++;wait=8;}break;
        case 4: if(ready()){type("POKE57342,3\r");step++;wait=8;}break;
        case 5: if(ready()){type("?PEEK(56832)\r");step++;wait=8;}break;
        case 6: if(ready()){type("POKE57342,4\r");step++;wait=8;}break;
        case 7: if(ready()){type("?PEEK(56832)\r");step++;wait=8;}break;
        case 8: if(ready()){f=frames;}break; } }
      if(dmx){ if(wait>0)wait--; else switch(step){
        // POKE (P, shifted O) 56832,9: the DigiMax's first DAC
        case 0: if(ready()){type("P\xCF""56832,9\r");step++;wait=8;}break;
        case 1: if(ready()){printf("DigiMax after POKE 56832,9: left %d, right %d (18 and 18: one channel on both sides)\n",t->dac_l,t->dac_r);type("P\xCF""56833,7\r");step++;wait=8;}break;
        case 2: if(ready()){printf("after POKE 56833,7: left %d, right %d (14 and 18: two channels)\n",t->dac_l,t->dac_r);f=frames;}break; } }
      if(opl){ if(wait>0)wait--; else switch(step){
        case 0: if(ready()){type("SYS49152\r");step++;wait=8;}break;
        case 1: if(ready()){printf("OPL2 status with its timers reset %02X (00), after timer 1 ran out %02X (C0)\n",peek(0xC200),peek(0xC201));step++;wait=12;}break;
        case 2: printf("a note: the OPL2's output went from %d to %d\n",omin,omax);f=frames;break; } }
      if(rtc){ if(wait>0)wait--; else switch(step){
        case 0: if(ready()){type("SYS49152\r");step++;wait=8;}break;
        case 1: if(ready()){printf("CIA 1's time of day: %02X:%02X:%02X.%X (set at reset: 3:45:10 PM, which reads 83:45:10)\n",peek(0xC200),peek(0xC201),peek(0xC202),peek(0xC203));step++;wait=100;}break;
        case 2: if(ready()){type("SYS49152\r");step++;wait=8;}break;
        case 3: if(ready()){printf("two seconds or so later: %02X:%02X:%02X.%X\n",peek(0xC200),peek(0xC201),peek(0xC202),peek(0xC203));f=frames;}break; } }
      if(reu){ if(wait>0)wait--; else switch(step){
        case 0: if(ready()){type("SYS49152\r");step++;wait=8;}break;
        case 1: if(ready()){f=frames;}break; } }
    }
    vs=t->vsync;
  }
  printf("screen memory:");for(int i=0;i<12;i++)printf(" %02X",peek(0x400+i));printf("\n");screen();
  if(reu){int at=0x200000+(reu==2?0x1F2345:0x012345);
    printf("C100:");for(int i=0;i<16;i++)printf(" %02X",peek(0xC100+i));printf("\nthe REU's memory in the SRAM at %06X:",at);for(int i=0;i<16;i++)printf(" %02X",peek(at+i));
    printf("\nstatus %02X (40: done, no error), address's top byte %02X\n",peek(0xC200),peek(0xC201));}
  if(what=="geo")printf("GeoRAM in the SRAM: block 3 byte 0 = %d, block 4 byte 0 = %d\n",peek(0x200000+3*256),peek(0x200000+4*256));
  printf("%d frames; SRAM rules broken: %ld\n",f,bad);
}
