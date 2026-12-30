from meta import *
def lst(m,o,n):
    p,k=meta(m); q=p+W(p+o); d={}
    while r[q]!=255 and len(d)<200: d[r[q]]=tuple(r[q+1:q+n]); q+=n
    return d
zone=lambda m:lst(m,0x0c,5)
warp=lambda m:lst(m,0x0e,3)
npos=lambda m:lst(m,0x10,8)
npc=lambda m:{k:v for k,v in lst(m,0x12,6).items()}
if __name__=='__main__':
    import sys
    for m in map(int,sys.argv[1:]): print(m,'zone',zone(m),'\n  npos',{hex(k):v[:2] for k,v in npos(m).items()},'\n  npc',{hex(k):v[:2] for k,v in npc(m).items()},'\n warp',warp(m))
