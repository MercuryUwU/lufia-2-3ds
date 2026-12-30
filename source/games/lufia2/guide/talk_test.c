// dl STATE SEED FRAMES EVERY OUTDIR : random/A play; saves picture+RAM each EVERY frames
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes.h"
#include "panel.h"
static u16 fb[240][256];
int main(int c,char**v){ static u8 rom[0x280000]; FILE*f=fopen(getenv("ROM"),"rb"); fread(rom,1,sizeof rom,f); fclose(f); snes_load(rom,sizeof rom); snes_reset(); g_fb=fb; 
 if(v[1][0]!='-'){f=fopen(v[1],"rb"); size_t n=snes_state_size(); u8*b=malloc(n); fread(b,1,n,f); fclose(f); if(snes_state_load(b,n)) return 1;}
 u32 r=atoi(v[2])*2654435761u|1; int N=atoi(v[3]),E=atoi(v[4]),left=0,m=0; u16 d=0;

 extern int game_talk(void); extern void panel_tick(void);
 int on=0, idle=0, ph=0, armed=0, taps=0, ch=0, prev=0, sk=0; long tk[4]={0};
 for(int i=1;i<=N;i++){ if(left--<=0){r^=r<<13;r^=r>>17;r^=r<<5; static const u16 D[4]={PAD_UP,PAD_DOWN,PAD_LEFT,PAD_RIGHT}; d=D[r>>5&3]; left=20+(r>>9)%70; m=(r>>20)%3;}
  int t=game_talk(); tk[t+1]++;
  if(!on && t>0){ on=1; idle=0; armed++; }          // the player presses START
  if(on){ if(t==-1) on=0; else if(t==0){ if(++idle>120) on=0; } else idle=0; }
  u16 pad=0;
  if(on){ if(t==2){ if((ph&3)<2) pad=PAD_A; if((ph++&3)==0) taps++; } else ph=0; sk++; }
  else if(t==-1){ if(prev!=-1) ch=0; if(++ch==100){ char p[200]; sprintf(p,"%s_%05d.ppm",v[5],i); f=fopen(p,"wb"); fprintf(f,"P6 256 224 255\n"); for(int y=0;y<224;y++)for(int x=0;x<256;x++){u16 q=fb[y][x];u8 o[3]={(q>>11)*8,(q>>5&63)*4,(q&31)*8};fwrite(o,1,3,f);} fclose(f);} if(ch>200) pad=(i%60<5)?((r>>3&1)?PAD_A:PAD_B):0; }
  else pad= S.ram[0x99b]&0x80 ? (i%40<5?PAD_B:0) : m==0? (i%60<5?PAD_A:0) : m==1? d : (i%30<5?PAD_A:0);
  prev=t; g_pad[0]=pad; snes_run_frame(); panel_tick();
  if(E&&i%E==0){ char p[200]; sprintf(p,"%s_%05d.ppm",v[5],i); f=fopen(p,"wb"); fprintf(f,"P6 256 224 255\n"); for(int y=0;y<224;y++)for(int x=0;x<256;x++){u16 q=fb[y][x];u8 o[3]={(q>>11)*8,(q>>5&63)*4,(q&31)*8};fwrite(o,1,3,f);} fclose(f);}
 }
 printf("%s talk-1/0/1/2 %ld %ld %ld %ld armed %d taps %d skipframes %d\n",v[1],tk[0],tk[1],tk[2],tk[3],armed,taps,sk); }
