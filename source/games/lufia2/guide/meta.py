import sys
import os
r=open(os.environ['ROM'],'rb').read()
def f(a): return ((a>>16)&0x7f)*0x8000|(a&0x7fff)
def W(p): return r[p]|r[p+1]<<8
def meta(m):
    t=f(0xCFFCBC)+3*m; a=r[t]|r[t+1]<<8|r[t+2]<<16; p=f(a); return p,W(p)
if __name__=='__main__':
    for m in map(int,sys.argv[1:]):
        p,n=meta(m); d=r[p:p+n+1]
        o=[d[2*i]|d[2*i+1]<<8 for i in range(16)]
        print(m,hex(p),n,[hex(x) for x in o])
        pts=sorted(set(x for x in o if x<n))+[n]
        for a,b in zip(pts,pts[1:]): print('  %d @%x:'%(o.index(a)*2,a),d[a:min(b,a+120)].hex(' '))
