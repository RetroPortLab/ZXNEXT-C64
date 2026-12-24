#!/usr/bin/env python3
# a formatted D64 with one BASIC program on it: mkd64.py out.d64 name file.prg
import sys
secs=lambda t: 21 if t<18 else 19 if t<25 else 18 if t<31 else 17
off=lambda t,s: (sum(secs(i) for i in range(1,t))+s)*256
d=bytearray(174848)
used={(18,0),(18,1)}
prg=open(sys.argv[3],'rb').read(); name=sys.argv[2].upper().encode()
# the file: track 17, every 10th sector as the drive would
t,s=17,0; chain=[]
for i in range(0,len(prg),254):
    chain.append((t,s)); used.add((t,s)); s=(s+10)%secs(t)
    while (t,s) in used: s=(s+1)%secs(t)
for n,(t,s) in enumerate(chain):
    part=prg[n*254:(n+1)*254]; o=off(t,s)
    if n+1<len(chain): d[o],d[o+1]=chain[n+1]
    else: d[o],d[o+1]=0,len(part)+1
    d[o+2:o+2+len(part)]=part
b=off(18,0); d[b:b+4]=bytes([18,1,0x41,0])
for t in range(1,36):
    bits=0
    for s in range(secs(t)):
        if (t,s) not in used: bits|=1<<s
    e=b+4*t; d[e]=bin(bits).count('1'); d[e+1]=bits&255; d[e+2]=(bits>>8)&255; d[e+3]=(bits>>16)&255
d[b+0x90:b+0xAB]=b'NEXTC64 TEST'.ljust(16,b'\xa0')+b'\xa0\xa0'+b'TK'+b'\xa0'+b'2A'+b'\xa0'*4
o=off(18,1); d[o],d[o+1]=0,0xFF
d[o+2]=0x82; d[o+3],d[o+4]=chain[0]; d[o+5:o+21]=name.ljust(16,b'\xa0'); d[o+30]=len(chain)&255; d[o+31]=len(chain)>>8
open(sys.argv[1],'wb').write(d)
