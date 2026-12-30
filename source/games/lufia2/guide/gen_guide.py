# makes games/lufia2/guide_data.h: the story steps, and for every door which part of its floor it is in
import sys
from reg import *
import pos, wcol
arrivals=collections.defaultdict(list)
for m in range(242):
    for e in exits(m): arrivals[m if e[8]==255 else e[8]].append((e[6],e[7]))
def big_reg(g,x,y):
    k=flood(g,x,y)
    if k<0: return -1
    if g.r.count(k)>6: return k
    for dx,dy in((0,1),(0,2),(0,-1),(0,-2),(1,0),(-1,0),(2,0),(-2,0),(0,3)):
        j=flood(g,x+dx,y+dy)
        if j>=0 and g.r.count(j)>6: return j
    return k
def best(m,x1,y1,x2,y2):                    # the cell of an area that people come to: (part, x, y)
    g=get(m)
    if not g: return 0,x1,y1
    ok={flood(g,x,y) for x,y in arrivals[m]}; cx,cy=(x1+x2-1)/2,(y1+y2-1)/2; c=[]
    for y in range(y1,max(y2,y1+1)):
        for x in range(x1,max(x2,x1+1)):
            k=big_reg(g,x,y)
            if k>=0: c.append((k not in ok,-min(g.r.count(k),40),abs(x-cx)+abs(y-cy),k,x,y))
    return min(c)[3:] if c else (0,x1,y1)
D=lambda m,i:best(m,*pos.zone(m)[i])[1:]
P=lambda m,i:pos.npos(m)[i][:2]
FOOT,SHIP,SUB,AIR=0,1,2,3
S=[ # flag, map, (x,y), text, mode, solid (being set means everything before is done)
(0x01,4,P(4,8),"Sell your finds to Tia"),
(0x77,3,D(3,2),"Go to the town's gate"),
(0x9e,5,D(5,1),"Train with the master",0,0),
(0x9f,5,D(5,11),"Beat the jelly",0,0),
(0xa0,5,D(5,8),"Go on with the lesson",0,0),
(0xa1,5,D(5,3),"Go on with the lesson",0,0),
(0xa2,5,D(5,4),"Go on with the lesson",0,0),
(0xa3,5,D(5,5),"Go on with the lesson",0,0),
(0xab,5,D(5,6),"Go on with the lesson",0,0),
(0x15,5,D(5,7),"Finish the lesson"),
(0x16,4,D(4,1),"Have dinner at Tia's house"),
(0x96,3,D(3,1),"Hear the news in town"),
(0x17,7,D(7,1),"Win the key in the cave"),
(0x35,8,D(8,1),"Pass the cave to Sundletan"),
(0x19,12,D(12,2),"Stop the earthquakes"),
(0x18,10,D(10,1),"Go back up in the cave"),
(0x1a,16,D(16,1),"Visit the king in the castle"),
(0x1b,20,D(20,3),"Chase the crown thieves"),
(0x1c,16,P(16,10),"Return the crown"),
(0xa9,24,D(24,1),"Find the boy Abel"),
(0x1d,27,D(27,1),"Win back the shrine key"),
(0x7d,23,P(23,4),"Give Hilda the key"),
(0x98,28,P(28,10),"Meet Hilda in Tanbel"),
(0x1e,28,P(28,1),"Spar with Guy in the square"),
(0x1f,36,D(36,1),"Save Hilda at the top"),
(0x20,29,(17,32),"Rest at Hilda's inn"),
(0x88,38,P(38,6),"Talk to Rochy, the rich man"),
(0x23,42,D(42,1),"Find the ruby in the cave"),
(0x24,42,P(42,2),"Talk to the prisoner"),
(0x25,38,P(38,6),"Sell the ruby to Rochy"),
(0x26,44,D(44,1),"Enter Parcelyte"),
(0x27,46,D(46,2),"Enter Parcelyte Castle"),
(0x28,47,P(47,6),"Talk to the king"),
(0x29,51,P(51,1),"Beat the left monster",0,2),
(0x2a,51,P(51,2),"Beat the right monster",0,2),
(0x2b,51,D(51,2),"Walk back to the stairs"),
(0x2c,51,D(51,3),"Beat both monsters at once"),
(0x1000+428,51,(8,7),"Take the Treasure Sword"),
(0x2d,47,P(47,6),"Bring the king the sword"),
(0x2e,61,D(61,1),"Climb the tower to Gades"),
(0x2f,47,P(47,6),"Report to the king"),
(0x30,68,D(68,1),"Clear the cave's bottom"),
(0x31,64,D(64,1),"Go back up to the bridge"),
(0x9a,69,D(69,1),"Enter Bound Kingdom"),
(0x32,70,D(70,1),"See the king of Bound"),
(0x33,74,D(74,1),"Save Prince Alex"),
(0x34,70,P(70,10),"Talk to the king of Bound"),
(0x85,82,D(82,1),"Climb the tower to Gades"),
(0x9c,85,D(85,1),"Work the tower's machine"),
(0x37,45,(5,5),"Go home to Selan"),
(0x39,93,D(93,1),"Save the baby at the top"),
(0x9d,86,D(86,1),"Go to the small shrine"),
(0x3a,103,P(103,1),"Find Jyad the shipbuilder"),
(0x3b,96,D(96,1),"Go to the giant tree"),
(0x3c,95,P(95,1),"Sleep at the inn, twice"),
(0x99,94,P(94,11),"Talk to Jyad at the harbour"),
(0x3e,106,D(106,1),"Sail with Jyad to Narcysus"),
(0x40,114,D(114,1),"Save the girls in the tower"),
(0x8e,119,D(119,2),"Fight Idura in the shrine"),
(0x7e,119,P(119,2),"Talk to Iris upstairs"),
(0x41,120,D(120,1),"Go down to the cellar"),
(0x42,122,P(122,1),"Ask about a ship"),
(0x43,125,P(125,1),"Talk to Lexis in his cave"),
(0x44,95,P(95,15),"Warp to Aleyn, see Jyad"),
(0x45,122,P(122,16),"Warp to Treadool, see Leefa"),
(0x46,126,D(126,1),"Pick the pretty flower"),
(0x47,123,P(123,13),"Bring Leefa the flower"),
(0x7f,122,P(122,13),"Board the ship with Lexis"),
(0x48,137,P(137,15),"Talk to the royal family",1),
(0x49,137,D(137,1),"Leave the king's hall",1),
(0x4a,38,P(38,9),"Ask Jaffy for a copy",1),
(0x4b,137,P(137,13),"Give Leon the copy",1),
(0x4c,144,D(144,1),"Catch the Icon thief",1),
(0x4d,136,D(136,1),"Say goodbye in Dankirk",1),
(0x95,139,P(139,9),"Have the watergate opened",1),
(0x4e,146,P(146,0x15),"Talk to Hans in the castle",1),
(0x4f,152,P(152,2),"Find the gem in the tower",1),
(0x50,146,D(146,1),"Go back to the princess",1),
(0x51,154,P(154,9),"Talk to Iris in Agurio",1),
(0x53,162,P(162,14),"Have the ship rebuilt",1),
(0x92,163,D(163,2),"Get the ship's plans back",1),
(0x54,166,D(166,1),"Visit the elf village",1),
(0x55,170,D(170,1),"Face Amon in the shrine",1),
(0x56,162,P(162,2),"Talk to Lexis in the lab",1),
(0x57,178,D(178,1),"Free the shrine's spirits",2),
(0x58,172,P(172,9),"Talk to Iris in Barnan",2),
(0x59,189,P(189,7),"Meet Iris in the tower",2),
(0x5a,199,P(199,2),"Help the old man",2),
(0x91,191,P(191,9),"Visit the old man",2),
(0x5c,202,P(202,9),"Visit the mermaid queen",2),
(0x5d,204,D(204,1),"Clear the undersea cave",2),
(0x5e,205,P(205,6),"Talk to the mermaid queen",2),
(0x86,207,D(207,1),"Take Dual Blade",2),
(0x5f,190,(23,20),"Look around in Chaed",2),
(0x60,162,P(162,2),"Talk to Lexis in the lab",2),
(0x61,213,D(213,1),"Cross the castle's jail",2),
(0x62,214,D(214,2),"Take the engine",2),
(0x63,162,P(162,2),"Bring Lexis the engine",2),
(0x64,217,P(217,5),"Talk to the elder",3),
(0x66,220,D(220,1),"Bring Lisa to the top",3),
(0x67,217,P(217,5),"Talk to the elder",3),
(0x69,224,D(224,1),"Bring Marie to the top",3),
(0x6a,217,P(217,5),"Talk to the elder",3),
(0x6c,228,D(228,1),"Bring Clare to the top",3),
(0x6e,162,P(162,2),"Rest until the ship is fixed",3),
(0x81,162,P(162,2),"Talk to Lexis in the lab",3),
(0x87,162,P(162,2),"Fight on to the airship",3),
(0x82,0,(132,135),"Fly to Doom Island",3),
(0x70,231,D(231,1),"Beat Gades",3),
(0x71,233,D(233,1),"Beat Amon",3),
(0x72,234,D(234,1),"Beat Erim",3),
(0x73,235,D(235,1),"Beat Daos",3),
(0x74,236,D(236,1),"Break the first stone",3),
(0x75,236,D(236,2),"Break the second stone",3),
(0x76,236,D(236,3),"Break the last stone",3),
]
# trips that are not doors: from map, x, y, to map, x, y, the flag that starts them
ENT=[(e[1],e[2]+1) for e in exits(236) if e[8]==235][0]
R=[(94,)+P(94,14)+(106,)+P(106,11)+(0x99,),(106,)+P(106,11)+(94,)+P(94,14)+(0x99,),
   (94,)+P(94,14)+(104,12,24,0x99),(104,)+P(104,6)+(94,)+P(94,14)+(0x99,),
   (0,132,135,230,25,34,0x87),(235,15,26,236)+ENT+(0x73,),(144,57,33,215,14,8,0x60)]
W=256
A=[[wcol.attr(x,y) for x in range(W)] for y in range(W)]
wall=[(e[1],e[2],e[3],e[4]) for e in exits(0)]
for a in wall:
    for y in range(a[1],a[3]):
        for x in range(a[0],a[2]): A[y][x]=99
def lab(ok):
    L=[[-1]*W for _ in range(W)]; sz=[]
    for y in range(W):
        for x in range(W):
            if L[y][x]>=0 or A[y][x] not in ok: continue
            q=[(x,y)]; L[y][x]=len(sz); c=0
            while q:
                a,b=q.pop(); c+=1
                for u,v in((a+1,b),(a-1,b),(a,b+1),(a,b-1)):
                    u&=255;v&=255
                    if L[v][u]<0 and A[v][u] in ok: L[v][u]=len(sz); q.append((u,v))
            sz.append(c)
    return L,sz
L,sz=lab({0,16,32}); SL,ssz=lab({48}); big=ssz.index(max(ssz))
used={}
sea=set(); lake=set()
for y in range(W):
    for x in range(W):
        if L[y][x]<0: continue
        for u,v in((1,0),(-1,0),(0,1),(0,-1)):
            k=SL[(y+v)&255][(x+u)&255]
            if k==big: sea.add(L[y][x])
            elif k>=0: lake.add(L[y][x])
for d in(-1,0,1):                           # Gratze: the shore is guarded, the only way in is the cave
    for u in range(199,204): sea.discard(L[33+d][u]); lake.discard(L[33+d][u])
num=lambda k: used.setdefault(k,len(used))|(128 if k in sea else 0)|(64 if k in lake else 0)
def sides(m,x1,y1,x2,y2):                   # the lands an entrance on the world can be entered from
    c=set()
    for y in range(y1-1,y2+1):
        for x in range(x1-1,x2+1):
            if (x1<=x<x2)!=(y1<=y<y2) and L[y&255][x&255]>=0: c.add(L[y&255][x&255])
    return [num(k) for k in sorted(c,key=lambda k:-sz[k])]
def wreg(x,y):
    for d in range(0,5):
        c=[L[(y+v)&255][(x+u)&255] for v in range(-d,d+1) for u in range(-d,d+1)]
        c=[k for k in c if k>=0]
        if c: k=max(c,key=lambda k:sz[k]); return num(k)
    return 127
def region(m,x,y):
    if m==0: return wreg(x,y)
    if m==1: return 0
    g=get(m)
    if not g: return 0
    return max(0,min(255,big_reg(g,x,y))) if x!=255 else 255
more=[]
for e in exits(0):
    k=sides(0,*e[1:5]); print(e[8],k)
    for q in k[1:]: more.append((0,e[1],e[2],e[8],e[6],e[7],0,q))
rs=[];rd=[];n=0
def pit(m,e):                               # ways that are not really there: pieces of floor kept outside the rooms
    g=get(m) if m>1 and e[1]!=255 and e[5]==0xf1 else None
    if m>1 and e[1]!=255 and get(m) and e[1]>=get(m).w: return 1
    if not g: return 0
    v=flood(g,0,0); return all(flood(g,e[1],e[2]+d) in(v,-1) for d in(0,1,-1))
for m in range(242):
    for e in exits(m):
        if m==11 and e[2]==11: x=8 if e[1] else 4; e=(e[0],x,12,x+1,13)+e[5:]       # see guide.h
        rs.append(62 if m==0 and e[8]==214 else (sides(0,*e[1:5])+[wreg(e[1],e[2])])[0] if m==0 else 0 if m==1 else 255 if e[1]==255 else 254 if pit(m,e) and not print('not there:',m,e) else best(m,*e[1:5])[0]); d=m if e[8]==255 else e[8]; rd.append(region(d,e[6],e[7]) if d<242 else 255); n+=1
def arr(name,a): return 'static const u8 %s[%d] = {\n'%(name,len(a))+''.join('    '+','.join(map(str,a[i:i+40]))+',\n' for i in range(0,len(a),40))+'};\n'
o='// Made by games/lufia2/guide/gen_guide.py. The story of Lufia II as steps (an event flag of the game and where it gets set),\n// and which part of its floor every door is in: two places have the same number if one can walk from one to the other.\n'
o+='enum { FOOT, SHIP, SUB, AIR };\n#define NDOOR %d\n'%n
o+='static const struct { u16 flag; u8 map, x, y, part, mode, solid; const char *what; } step[] = {\n'
for s in S:
    f,m,(x,y),t=s[:4]; mode=s[4] if len(s)>4 else 0; sol=0 if len(s)>5 else 1
    o+='    { 0x%02X, %d, %d, %d, %d, %d, %d, "%s" },\n'%(f,m,x,y,region(m,x,y),mode,sol,t)
o+='};\n// rides: from map, x, y, to map, x, y, the flag that starts them (0: always; an entrance with land on both sides), and the two parts\nstatic const u8 ride[][9] = {\n'
for q in R: o+='    { %s, %d, %d },\n'%(', '.join(map(str,q)),region(*q[:3]),region(*q[3:6]))
for q in more: o+='    { %s, %d, %d },\n'%(', '.join(map(str,q[:7])),q[7],region(*q[3:6]))
o+='};\n'+arr('door_part',rs)+arr('door_to',rd)
rep=[]
for k in used: 
    x,y=next((x,y) for y in range(W) for x in range(W) if L[y][x]==k); rep.append('{ %d, %d, %d }'%(x,y,num(k)))
o+='// one cell of every land on the world, and its number\nstatic const u8 land_cell[%d][3] = {\n'%len(rep)+''.join('    '+', '.join(rep[i:i+8])+',\n' for i in range(0,len(rep),8))+'};\n'
open(sys.argv[1],'w').write(o); print(n,len(S),len(used),max(len(s[3]) for s in S))
