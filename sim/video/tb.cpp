// video_c64.v alone: a C64-shaped picture in: mode720, border + 2*pal576, 4:3, NTSC, frames, picture.ppm, the output's frame measured
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include "Vvideo_c64.h"
#include "Vvideo_c64___024root.h"
#define V(x) t->rootp->video_c64__DOT__##x
int main(int argc,char**argv){
	int m720=atoi(argv[1]), border=atoi(argv[2])&1, a43=atoi(argv[3]), ntsc=argc>4?atoi(argv[4]):0, lines=ntsc?263:312, dots=ntsc?2080:2016, frames=argc>5?atoi(argv[5]):7; const char*out=argc>6?argv[6]:0;
	Vvideo_c64*t=new Vvideo_c64; t->mode720=m720; t->border=border; t->aspect43=a43; t->rst=1; t->ntsc=ntsc; t->mask=getenv("MASK")?atoi(getenv("MASK")):0; t->pos=0; t->pal576=atoi(argv[2])>>1;
	// times in femtoseconds: clk_sys 21.525 MHz, clk_pix 27, clk_vid 27 or 74.25
	double ps=ntsc?1e9*33/40/27/2:1e9*6/7/27/2, pp=1e9/27.0/2, pv=m720?1e9/74.25/2:pp; double ts=0,tp=1.7,tv=m720?3.1:1.7;
	long sc=0; int W=m720?1280:720, H=m720?720:576; std::vector<uint8_t> im(W*H*3,0);
	long vclk=0, hlen=0, lastlen=-1, fl=0, flen=0; int ox=0, oy=0, fr=0; bool phs=0, pvs=0, pde=0; std::vector<long> lens; long fstart=0; int first_de_x=-1,last_de_x=-1, de_lines=0; bool line_de=0;
	int gx0=99999,gx1=-1,gy0=99999,gy1=-1; int picx0=99999,picx1=-1,picy0=99999,picy1=-1;
	while(fr<frames){
		double m=std::min(ts,std::min(tp,tv));
		if(ts==m){ t->clk_sys=!t->clk_sys; ts+=ps; if(t->clk_sys){
			long c=sc%dots, l=(sc/dots)%lines; sc++;
			int x0=ntsc?123:107,y0=ntsc?19:28,yn=ntsc?240:270,hs0=ntsc?16:10; int x=c/4-x0,y=l-y0;
			t->hs_in=c/4>=hs0&&c/4<hs0+38; t->vs_in=ntsc?l<4:(l>=307&&l<311); t->hbl_in=!(x>=0&&x<384); t->vbl_in=!(y>=0&&y<yn); t->ce_pix=(c&3)==2;
			int sy=(yn-200)/2; bool edge=x==0||x==383||y==0||y==yn-1, win=x>=32&&x<352&&y>=sy&&y<sy+200, wedge=win&&(x==32||x==351||y==sy||y==sy+199);
			t->r_in=edge?63:wedge?0:win?(x&63):8; t->g_in=edge?0:wedge?63:win?(y&63):8; t->b_in=edge?0:wedge?0:win?((x^y)&1?40:20):24;
			if(sc>2000) t->rst=0; } }
		if(!m720){ if(tp==m){ t->clk_pix=!t->clk_pix; t->clk_vid=t->clk_pix; tp+=pp; tv=tp; } }
		else { if(tp==m){ t->clk_pix=!t->clk_pix; tp+=pp; } if(tv==m){ t->clk_vid=!t->clk_vid; tv+=pv; } }
		t->eval();
		static bool pcv=0; bool cv=t->clk_vid; if(cv&&!pcv){
			bool de=V(h_de), hs=m720?V(h_hs):!V(h_hs), vs=m720?V(h_vs):!V(h_vs); uint32_t rgb=V(h_rgb);
			vclk++; hlen++; flen++;
			if(hs&&!phs){ lens.push_back(hlen); hlen=0; ox=-1; if(line_de){ oy++; de_lines++; } line_de=0; }
			if(de){ if(!line_de){ line_de=1; ox=0; } if(fr==frames-1&&ox<W&&oy<H){ uint8_t*p=&im[(oy*W+ox)*3]; p[0]=rgb>>16;p[1]=rgb>>8;p[2]=rgb; if((rgb>>8&255)>200&&(rgb>>16&255)<60){ if(ox<gx0)gx0=ox; if(ox>gx1)gx1=ox; if(oy<gy0)gy0=oy; if(oy>gy1)gy1=oy; } if((rgb>>16&255)>200&&(rgb>>8&255)<60){ if(ox<picx0)picx0=ox; if(ox>picx1)picx1=ox; if(oy<picy0)picy0=oy; if(oy>picy1)picy1=oy; } } ox++; }
			if(vs&&!pvs){ long mn=1e9,mx=0,odd=0; for(long x:lens){ if(x<mn)mn=x; if(x>mx)mx=x; } long nom=m720?(ntsc?1573:1584):ntsc?858:864; if(lens.size()>2){lens.erase(lens.begin());} for(long x:lens) if(x!=nom) odd++;
				printf("frame %d: %ld clocks (%.4f ms), %zu lines, lengths %ld..%ld (%ld not %ld), %d lines with picture\n",fr,flen,flen*pv*2/1e6,lens.size(),mn,mx,odd,nom,de_lines);
				lens.clear(); flen=0; fr++; oy=0; de_lines=0; }
			phs=hs; pvs=vs; }
		pcv=cv; }
	printf("C64 frame: %.4f ms.  Red frame (the border's edge) on the output: x %d..%d, y %d..%d of %dx%d\n",(double)dots*lines*ps*2/1e6,picx0,picx1,picy0,picy1,W,H);
	printf("the screen (320x200): x %d..%d, y %d..%d\n",gx0,gx1,gy0,gy1);
	if(out){FILE*f=fopen(out,"wb");fprintf(f,"P6\n%d %d\n255\n",W,H);fwrite(im.data(),1,im.size(),f);fclose(f);}
	return 0; }
