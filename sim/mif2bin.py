import re,sys
# a Quartus .mif to a binary (for simulation with your own ROM dumps)
t=re.sub(r'--.*','',open(sys.argv[1],encoding='latin-1').read()); t=re.sub(r'%.*?%','',t,flags=re.S)
n=int(re.search(r'DEPTH\s*=\s*(\d+)',t)[1]); o=bytearray(n); body=t[t.upper().index('BEGIN')+5:]
for m in re.finditer(r'(?:\[([0-9A-F]+)\.\.([0-9A-F]+)\]|([0-9A-F]+))\s*:\s*([0-9A-F\s]+?);',body,re.I):
    d=[int(x,16) for x in m[4].split()]
    if m[1]:
        a,b=int(m[1],16),int(m[2],16)
        for i in range(a,b+1): o[i]=d[(i-a)%len(d)]
    else:
        a=int(m[3],16); o[a:a+len(d)]=bytes(d)
open(sys.argv[2],'wb').write(o)
