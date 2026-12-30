import sys
from ram import ram
from meta import r
import collections,os
b=ram(os.environ['STATES']+'/world.st'); w=lambda a:b[a]|b[a+1]<<8
P=lambda a:w(a)|b[a+2]<<16
off=lambda a:((a>>16&0x7f)<<15)|(a&0x7fff)
def cell(x,y):
    i=(w(0x14040+(y>>1)*256+(x>>1)*2)*8+(x&1)*2+(y&1)*4)&0xffff
    o=off(P(0xE3) if i&0x8000 else P(0xDF))+i
    return (r[o]|r[o+1]<<8)
def attr(x,y): return r[off(P(0xE7))+(cell(x,y)&1023)*5+4]
if __name__=='__main__':
    c=collections.Counter(attr(x,y) for y in range(256) for x in range(256)); print(c.most_common())
    c=collections.Counter(cell(x,y)>>10 for y in range(256) for x in range(256)); print(c)
    from PIL import Image
    im=Image.new('RGB',(256,256)); vals=[v for v,_ in c.most_common()]
    import colorsys
    ks=sorted(set(attr(x,y) for y in range(256) for x in range(256)))
    for y in range(256):
        for x in range(256):
            k=ks.index(attr(x,y)); im.putpixel((x,y),tuple(int(255*q) for q in colorsys.hsv_to_rgb(k/len(ks),1,.5+.5*(k%2))))
    print(ks); im=im.resize((1024,1024),0); im.save('wc.png')
    print(attr(0x2f>>0,0x30))
