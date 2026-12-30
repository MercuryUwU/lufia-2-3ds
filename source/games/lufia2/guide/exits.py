from meta import *
def exits(m):
    p,n=meta(m); q=p+W(p+6); o=[]
    while r[q]!=255 and len(o)<200:
        o.append(tuple(r[q:q+9])); q+=9
    return o
if __name__=='__main__':
    import collections
    ty=collections.Counter()
    wd=[]
    for m in range(1,242):
        for e in exits(m):
            ty[e[5]]+=1
            if e[8]==0 : wd.append((m,e[0],e[6],e[7],hex(e[5])))
            if e[8]>241: print('odd',m,e)
    print(ty); print(len(wd),wd)
    print([m for m in range(1,242) if not exits(m)])
