import sys
from ram import ram
from meta import *
from exits import exits
import os,collections
class M: pass
def load(m):
    f=os.environ['STATES']+'/%03d.st'%m
    if not os.path.exists(f): return None
    b=ram(f); w=lambda a:b[a]|b[a+1]<<8
    if w(0x5AC)!=m: return None
    g=M(); g.w,g.h=w(0x1D010),w(0x1D018); p=w(0x1D00A); g.b=b
    if not g.w: g.w,g.h=w(0x1D014),w(0x1D01C)
    g.a=[b[0x10001+p+2*i]>>2&3 for i in range(g.w*g.h)]
    g.r=[-1]*(g.w*g.h); g.n=0
    return g
def flood(g,x,y):
    if not(0<=x<g.w and 0<=y<g.h): return -1
    i=y*g.w+x
    if g.r[i]>=0: return g.r[i]
    k=g.n; g.n+=1; g.r[i]=k; q=[(x,y)]
    while q:
        x,y=q.pop(); i=y*g.w+x
        for nx,ny,ok in((x,y-1,not g.a[i]&1),(x-1,y,not g.a[i]&2),(x,y+1,y+1<g.h and not g.a[i+g.w]&1),(x+1,y,x+1<g.w and not g.a[i+1]&2)):
            if ok and 0<=nx<g.w and 0<=ny<g.h and g.r[ny*g.w+nx]<0: g.r[ny*g.w+nx]=k; q.append((nx,ny))
    return k
maps={}
def get(m):
    if m not in maps: maps[m]=load(m)
    return maps[m]
if __name__=='__main__':
    arr=collections.defaultdict(list)
    for m in range(242):
        for e in exits(m): 
            arr[m if e[8]==255 else e[8]].append((e[6],e[7],m,e[0]))
    for m in range(2,242):
        g=get(m)
        if not g: print(m,'NOSTATE'); continue
        d=collections.defaultdict(list)
        for e in exits(m):
            if e[1]==255: continue
            d[flood(g,e[1],e[2])].append('>%d#%d'%(e[8],e[0]))
        for x,y,f,i in arr[m]:
            d[flood(g,x,y)].append('<%d'%f)
        sz=collections.Counter(g.r)
        print(m,g.w,g.h,' | '.join('%d(%d): %s'%(k,sz[k],' '.join(dict.fromkeys(v))) for k,v in sorted(d.items())))
