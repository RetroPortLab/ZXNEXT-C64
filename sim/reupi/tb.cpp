// NEXTC64 bench for the 16 MB REU on the Pi: the C64 with next/pi_bridge.v
// (sim/reupi/tb_reupi.sv) and the real pi/piram.c (its HOSTTEST build) run in
// a thread against a model of the Pi's GPIO block.  From sim/cart/tb.cpp.
//   tb roms-folder reu3|reu3x frames      (reu3x: no Pi program: every read FF)
// PISLOW=n: the Pi does one GPIO access every n clocks (default 8, about 250 ns).
#include "Vtb_reupi.h"
#include "verilated.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <unistd.h>
// ---- the Pi: its GPIO block, and piram.c's turns (one GPIO access, then the bench's clocks)
extern "C" { uint16_t pi_ram[64u*512*1024]; int piram_main(void); }
static uint32_t pi_latch, pi_fsel[3]={0,0,0}, fpga_out, fpga_oe; static long pi_ops;
static std::mutex mx; static std::condition_variable cv; static int turn=0;
static uint32_t pi_dir(){uint32_t m=0;for(int n=0;n<28;n++)if(((pi_fsel[n/10]>>(n%10*3))&7)==1)m|=1u<<n;return m;}
static uint32_t pins(){uint32_t d=pi_dir();return (pi_latch&d)|(fpga_out&fpga_oe&~d);}
static void pi_yield(){std::unique_lock<std::mutex> l(mx);pi_ops++;turn=0;cv.notify_all();cv.wait(l,[]{return turn==1;});}
extern "C" {
uint32_t pi_gpio_lev(void){pi_yield();return pins();}
void pi_gpio_set(uint32_t m){pi_yield();pi_latch|=m;}
void pi_gpio_clr(uint32_t m){pi_yield();pi_latch&=~m;}
void pi_gpio_fsel(int r,uint32_t v){pi_yield();pi_fsel[r]=v;}
uint32_t pi_gpio_fsel_get(int r){return pi_fsel[r];}
void pi_sim_wait(int n){while(n-->0)pi_yield();}
}
static void pi_turn(){std::unique_lock<std::mutex> l(mx);turn=1;cv.notify_all();cv.wait(l,[]{return turn==0;});}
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
  int reu=what=="reu3"||what=="reu3x"?3:0;int pion=what=="reu3";int slow=getenv("PISLOW")?atoi(getenv("PISLOW")):8;long dma=0;
  int dmx=what=="digimax";
  if(what=="geo")crt_none(1);else if(what=="none"||reu||dmx)crt_none(0);
  else{FILE*h=fopen(v[2],"rb");if(!h){printf("no file\n");return 1;}int c;while((c=fgetc(h))!=EOF)file.push_back(c);fclose(h);
    int r=crt_load(file.size());printf("crt_load: %d (type %d), %zu writes to the core's registers\n",r,crt_type(),regs.size());if(r){crt_none(0);}}
  auto*t=new Vtb_reupi;t->user_pb_i=0xFF;t->user_flag2_n=1;t->reset=1;t->ntsc=0;t->iec_data_i=t->iec_clk_i=1;t->cass_sense=t->cass_read=1;t->sid_digifix=1;t->sid_filter=3;
  t->pi_enable=1;t->cart_id=255;t->cart_exrom=t->cart_game=1;t->reu_cfg=reu;t->digimax=dmx?1:0;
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
    const uint8_t tab[9]={0x00,0xC1, 0x45,0x23,(uint8_t)0xF1, 0x10,0x00, 0x00,0x00};for(int i=0;i<9;i++)poke(0xC040+i,tab[i]);}
  long c=0,bad=0;int f=0,vs=0,step=0,wait=0;uint32_t pa=0;uint16_t pd=0;size_t ri=0;
  while(f<frames){
    t->sram_din=ram[t->sram_a];
    t->clk_sys=1;t->eval();
    if(!t->sram_we_n&&(t->sram_a!=pa||t->sram_dout!=pd||t->sram_drive!=0xFFFF||!t->sram_oe_n))bad++;
    t->clk_sys=0;t->eval();
    fpga_out=t->pi_out;fpga_oe=t->pi_oe;
    if(pion&&c==3000){turn=1;std::thread(piram_main).detach();std::unique_lock<std::mutex> l(mx);cv.wait(l,[]{return turn==0;});}
    else if(pion&&c>3000&&c%slow==0)pi_turn();
    t->pi_in=pins();
    if(!t->sram_we_n&&getenv("DIAG")&&pa!=t->sram_a&&(t->sram_a>=0x8000||(t->sram_a>=0x6F00&&t->sram_a<0x7000)))printf("  write at word %06X (%04X) id %d\n",t->sram_a,t->sram_dout,t->cart_id);
    if(!t->sram_we_n){uint16_t&w=ram[t->sram_a];if(!t->sram_ub_n)w=(w&0xFF)|(t->sram_dout&0xFF00);if(!t->sram_lb_n)w=(w&0xFF00)|(t->sram_dout&0xFF);if(!t->sram_oe_n)bad++;if(t->sram_drive!=0xFFFF)bad++;}
    pa=t->sram_a;pd=t->sram_dout;
    c++;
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
      if(reu){ if(wait>0)wait--; else switch(step){
        case 0: if(ready()){printf("Pi program running: %d (64 MB: %d)\n",t->pi_present,t->pi_big);type("SYS49152\r");step++;wait=8;}break;
        case 1: if(ready()){f=frames;}break; } }
    }
    vs=t->vsync;
  }
  printf("screen memory:");for(int i=0;i<12;i++)printf(" %02X",peek(0x400+i));printf("\n");screen();
  if(reu){int at=0xF12345;
    printf("C100:");for(int i=0;i<16;i++)printf(" %02X",peek(0xC100+i));printf("\nthe REU's memory on the Pi at %06X:",at);for(int i=0;i<16;i++){int a=at+i;printf(" %02X",(a&1)?pi_ram[a>>1]&0xFF:pi_ram[a>>1]>>8);}
    printf("\nstatus %02X (40: done, no error), address's top byte %02X; the Pi's GPIO accesses %ld; program still running %d\n",peek(0xC200),peek(0xC201),pi_ops,t->pi_present);}
  if(what=="geo")printf("GeoRAM in the SRAM: block 3 byte 0 = %d, block 4 byte 0 = %d\n",peek(0x200000+3*256),peek(0x200000+4*256));
  printf("%d frames; SRAM rules broken: %ld\n",f,bad);fflush(stdout);_exit(0);
}
