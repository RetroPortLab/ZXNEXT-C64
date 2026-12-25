// NEXTC64 drive bench: the C64 and the 1541 with a disk put in the SRAM by
// the firmware's own code (fw/d64.c).
//   tb roms-folder disk.d64|.g64 ntsc(0/1) out.d64 [steps]
// It is slow (half a frame a second), so it can stop at frame FMAX, leaving
// everything in the file CK_OUT, and go on from there with CK_IN.
// Lists the disk, loads and runs its first program, saves it again as NEW
// and puts the written tracks back in the file the way the firmware does.
#include "Vtb_drive.h"
#include "verilated.h"
#include "verilated_save.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
extern "C" {
#include "../../fw/d64.h"
}
static uint16_t ram[1<<21];
static std::vector<uint8_t> file;
static uint32_t mem_at; static long fwrites;
extern "C" {
int disk_file_read(uint32_t off,uint8_t*b,unsigned n){if(off+n>file.size())return 0;memcpy(b,&file[off],n);return 1;}
int disk_file_write(uint32_t off,const uint8_t*b,unsigned n){if(off+n>file.size())return 0;memcpy(&file[off],b,n);fwrites++;return 1;}
void disk_mem_at(uint32_t w){mem_at=w;}
void disk_mem_put(uint16_t w){ram[mem_at++]=w;}
uint16_t disk_mem_get(uint32_t w){return ram[w];}
}
static void load(const std::string&f,int at){FILE*h=fopen(f.c_str(),"rb");if(!h){printf("no %s\n",f.c_str());exit(1);}int c;while((c=fgetc(h))!=EOF){uint16_t&w=ram[at>>1];w=(at&1)?(w&0xFF)|(c<<8):(w&0xFF00)|c;at++;}fclose(h);}
static int peek(int a){return ((a&1)?ram[a>>1]>>8:ram[a>>1])&0xFF;}
static void poke(int a,int v){uint16_t&w=ram[a>>1];w=(a&1)?(w&0xFF)|(v<<8):(w&0xFF00)|v;}
static void type(const char*s){int n=0;for(;*s;s++)poke(0x277+n++,(uint8_t)*s);poke(0xC6,n);}
static std::string line(int r){std::string s;for(int q=0;q<40;q++){int b=peek(0x400+r*40+q)&0x7F;s+=b==0?'@':b<27?'A'+b-1:b>=32&&b<64?b:'.';}return s;}
static void screen(){for(int r=0;r<25;r++){std::string s=line(r);if(s.find_first_not_of(' ')!=std::string::npos)printf("  |%s|\n",s.c_str());}}
// READY. on the line above the cursor
static bool ready(){int r=peek(0xD6);return r>0&&line(r-1).compare(0,6,"READY.")==0&&peek(0xC6)==0;}
int main(int n,char**v){
  setvbuf(stdout,0,_IOLBF,0);std::string d=v[1];int ntsc=atoi(v[3]);int steps=n>5?atoi(v[5]):99;
  for(int i=0;i<32768;i++)ram[i]=(i&32)?0xFFFF:0;
  int par=getenv("DOLPHIN")!=0;   // DolphinDOS: its KERNAL, its 32 KB drive ROM, the parallel cable
  if(par){load(d+"/dol_C64.bin",0x10000);load(d+"/chargen.bin",0x14000);load(d+"/c1541_dolphin.bin",0x18000);}
  else{load(d+"/std_C64.bin",0x10000);load(d+"/chargen.bin",0x14000);load(d+"/c1541.bin",0x18000);load(d+"/c1541.bin",0x1C000);}
  {FILE*h=fopen(v[2],"rb");if(!h){printf("no disk\n");return 1;}int c;while((c=fgetc(h))!=EOF)file.push_back(c);fclose(h);}
  std::vector<uint8_t> orig=file;
  if(!disk_load(file.size())){printf("not a disk\n");return 1;}
  printf("disk in the SRAM (%s): track 1 %d bytes, 18 %d, 35 %d, half track 1 %d\n",disk_is_g64()?"G64":"D64",ram[0x20000>>1],ram[(0x20000+34*0x2000)>>1],ram[(0x20000+68*0x2000)>>1],ram[(0x20000+0x2000)>>1]);
  auto*t=new Vtb_drive;t->par=par;t->reset=1;t->drive_reset=1;t->ntsc=ntsc;t->keys=0;t->present=1;
  long c=0,bad=0;int f=0,vs=0,step=0,wait=0;uint32_t pa=0;uint16_t pd=0;int saved=0,mintr=99,maxtr=0;long led_on=0;
  int fmax=getenv("FMAX")?atoi(getenv("FMAX")):4000;
  #define ST(o) o(c)o(bad)o(f)o(vs)o(step)o(wait)o(pa)o(pd)o(saved)o(mintr)o(maxtr)o(led_on)o(fwrites)
  if(getenv("CK_IN")){VerilatedRestore is;is.open(getenv("CK_IN"));is>>*t;
    #define RD(x) is.read(&x,sizeof x);
    ST(RD) is.read(ram,sizeof ram);is.read(file.data(),file.size());printf("(going on from frame %d, step %d)\n",f,step);}
  #define WR(x) os.write(&x,sizeof x);
  auto ck=[&](std::string fn){VerilatedSave os;os.open(fn.c_str());os<<*t;ST(WR) os.write(ram,sizeof ram);os.write(file.data(),file.size());};
  int every=getenv("CK_EVERY")?atoi(getenv("CK_EVERY")):0,lastck=f,wantck=0;
  while(step<steps&&f<fmax){
    t->sram_din=ram[t->sram_a];
    t->clk_sys=1;t->eval();
    if(!t->sram_we_n&&(t->sram_a!=pa||t->sram_dout!=pd||t->sram_drive!=0xFFFF||!t->sram_oe_n))bad++;
    t->clk_sys=0;t->eval();
    if(!t->sram_we_n){uint16_t&w=ram[t->sram_a];if(!t->sram_ub_n)w=(w&0xFF)|(t->sram_dout&0xFF00);if(!t->sram_lb_n)w=(w&0xFF00)|(t->sram_dout&0xFF);if(!t->sram_oe_n)bad++;if(t->sram_drive!=0xFFFF)bad++;}
    pa=t->sram_a;pd=t->sram_dout;
    c++;if(c==4000){t->reset=0;t->drive_reset=0;}
    t->mounted=c==8000;
    if(t->led)led_on++;
    if(t->track<mintr)mintr=t->track;if(t->track>maxtr)maxtr=t->track;
    if(getenv("DIAG")){static int ls=-1,lp=-1,lw=-1,lm2=-1,ll=-1,lt2=-1;static long syncs=0,lsy=1;if(!t->dbg_sync_n&&lsy)syncs++;lsy=t->dbg_sync_n;
      if(t->dbg_stp!=ls||t->dbg_present!=lp||t->dbg_wps!=lw||t->motor!=lm2||t->led!=ll||t->track!=lt2){fprintf(stderr,"%9.2f ms: stp %d motor %d light %d half track %d present %d wps %d len %d syncs %ld\n",c/31500.0,t->dbg_stp,t->motor,t->led,t->track,t->dbg_present,t->dbg_wps,t->dbg_len,syncs);ls=t->dbg_stp;lp=t->dbg_present;lw=t->dbg_wps;lm2=t->motor;ll=t->led;lt2=t->track;}}
    {static int lt=-1,lm=-1;if(t->track!=lt||t->motor!=lm){fprintf(stderr,"  (frame %d: half track %d, motor %d, track length %d)\n",f,t->track,t->motor,t->dbg_len);lt=t->track;lm=t->motor;}}
    // the firmware's part: a written track back into the file
    if(t->saved!=saved){int k=(t->saved-saved)&15;saved=t->saved;int s=k==1?disk_save_track(t->saved_track):(disk_save_all(),-1);printf("  [frame %d] half track %d put back: %d sectors\n",f,t->saved_track,s);}
    if(t->vsync&&!vs){f++;if(f%100==0)fprintf(stderr,"f%d\n",f);
      if(wait>0)wait--;
      else switch(step){
        case 0: if(f>=(getenv("F0")?atoi(getenv("F0")):150)&&ready()){printf("frame %d: LOAD\"$\",8\n",f);type("LOAD\"$\",8\r");step++;wait=10;}break;
        case 1: if(ready()){printf("frame %d: loaded, LIST (head at half track %d, drive light on %ld ms)\n",f,t->track,led_on/(ntsc?32727:31500));type("LIST\r");step++;wait=40;}break;
        case 2: screen();printf("frame %d: LO\"*\",8,1\n",f);type("L\xCF\"*\",8,1\r");step++;wait=10;break;
        case 3: if(ready()){printf("frame %d: loaded, RUN\n",f);type("RUN\r");step++;wait=40;}break;
        case 4: screen();printf("frame %d: SAVE\"NEW\",8\n",f);type("S\xC1\"NEW\",8\r");step++;wait=10;break;
        case 5: if(ready()){printf("frame %d: saved; waiting for the drive to stop\n",f);step++;wait=10;}break;
        case 6: if(!t->motor&&!t->modified){printf("frame %d: motor off\n",f);type("LOAD\"$\",8\r");step++;wait=10;}break;
        case 7: if(ready()){type("LIST\r");step++;wait=40;}break;
        case 8: screen();step++;break;
        default: step=99;
      }
    }
    if(every&&t->vsync&&!vs&&f-lastck>=every)lastck=f,wantck=1;
    vs=t->vsync;
    if(wantck){wantck=0;ck("/tmp/ck_"+std::to_string(f));fprintf(stderr,"  (checkpoint at frame %d)\n",f);}
  }
  if(getenv("CK_OUT"))ck(getenv("CK_OUT"));
  printf("%d frames; SRAM rules broken: %ld; head between half tracks %d and %d; file writes %ld\n",f,bad,mintr,maxtr,fwrites);
  // what changed in the file, and NEW's contents against the first program's
  int ch=0;for(size_t i=0;i<file.size();i+=256)if(memcmp(&file[i],&orig[i],256))ch++;
  printf("sectors changed in the file: %d\n",ch);
  auto off=[](int tr,int s){int nn=0;for(int i=1;i<tr;i++)nn+=i<18?21:i<25?19:i<31?18:17;return (nn+s)*256;};
  auto get=[&](int e){std::vector<uint8_t> o;int o0=off(18,1)+e*32;int tr=file[o0+3],s=file[o0+4];int guard=0;while(tr&&guard++<800){int o1=off(tr,s);int nt=file[o1],ns=file[o1+1];int len=nt?254:ns-1;o.insert(o.end(),&file[o1+2],&file[o1+2+len]);tr=nt;s=ns;}return o;};
  if(!disk_is_g64()){
    int o0=off(18,1);for(int e=0;e<8;e++){if(!file[o0+e*32+2])continue;std::string nm;for(int i=0;i<16;i++){int ch2=file[o0+e*32+5+i];if(ch2!=0xA0)nm+=(char)ch2;}printf("  entry %d: type %02X \"%s\" %d blocks\n",e,file[o0+e*32+2],nm.c_str(),file[o0+e*32+30]);}
    if(file[o0+32+2]){auto a=get(0),b=get(1);printf("NEW %s the first program (%zu and %zu bytes)\n",a==b?"is the same as":"DIFFERS from",b.size(),a.size());}
  }
  FILE*h=fopen(v[4],"wb");fwrite(file.data(),1,file.size(),h);fclose(h);
}
