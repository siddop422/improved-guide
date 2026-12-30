// BREACH: Zero Hour v12 - tactical SWAT CQB (Win32 + OpenGL, SAPI voices)
// v12: graphics + optimisation pass. Gameplay/AI/voices unchanged from v11.
//   TAB or P = settings (ESC pauses too)   L = weapon flashlight   F11 = fullscreen
//   Settings are saved to breach.ini next to the exe. MSAA applies on restart.
// Build: same as v11 (needs vo.h + voice resources), link opengl32 glu32 winmm ole32 sapi
#include <windows.h>
#include <mmsystem.h>
#include <sapi.h>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#define max(a,b) ((a)>(b)?(a):(b))
#define min(a,b) ((a)<(b)?(a):(b))
const int W=640,H=360,M=20;
// ---- v12 settings (saved to breach.ini) ----
struct Settings{int preset=2,light=2,shadow=2,detail=2,particles=2,post=1,msaa=4,vsync=1,fpscap=0,fs=0,fov=72,bright=105,sens=100,showfps=0;};
Settings set;int setSel=0,prevState=0;bool torch=false;extern bool staticDirty;float fpsVal=0;
void applyPreset(){int p=set.preset;
 if(p==0){set.light=0;set.shadow=0;set.detail=0;set.particles=0;set.post=0;set.msaa=0;}
 if(p==1){set.light=1;set.shadow=1;set.detail=1;set.particles=1;set.post=1;set.msaa=2;}
 if(p==2){set.light=2;set.shadow=2;set.detail=2;set.particles=2;set.post=1;set.msaa=4;}
 if(p==3){set.light=2;set.shadow=2;set.detail=2;set.particles=2;set.post=1;set.msaa=8;}
 staticDirty=true;}
void saveSettings(){FILE*f=fopen("breach.ini","w");if(!f)return;
 fprintf(f,"%d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",set.preset,set.light,set.shadow,set.detail,set.particles,set.post,set.msaa,set.vsync,set.fpscap,set.fs,set.fov,set.bright,set.sens,set.showfps);fclose(f);}
void loadSettings(){FILE*f=fopen("breach.ini","r");if(!f)return;
 if(fscanf(f,"%d %d %d %d %d %d %d %d %d %d %d %d %d %d",&set.preset,&set.light,&set.shadow,&set.detail,&set.particles,&set.post,&set.msaa,&set.vsync,&set.fpscap,&set.fs,&set.fov,&set.bright,&set.sens,&set.showfps)!=14)set=Settings();
 fclose(f);auto cl=[](int&v,int a,int b){v=v<a?a:v>b?b:v;};
 cl(set.preset,0,4);cl(set.light,0,2);cl(set.shadow,0,2);cl(set.detail,0,2);cl(set.particles,0,2);cl(set.post,0,1);
 set.msaa=set.msaa>=8?8:set.msaa>=4?4:set.msaa>=2?2:0;cl(set.vsync,0,1);cl(set.fpscap,0,3);cl(set.fs,0,1);
 cl(set.fov,60,90);cl(set.bright,70,130);cl(set.sens,40,220);cl(set.showfps,0,1);}
const char* LEVEL[M]={
"####################","#....#.....#.......#","#....#.....D.......#","#....D.....#.......#","#....#.....#####D###",
"##D######D##.......#","#..................#","#..................#","###D####..####D#####","#......#..#........#",
"#......#..#........#","#......#..D........#","########..##########","#......#..#........#","#......D..#........#",
"#......#..D........#","########..##########","#........ .........#","#..................#","####################"};
char mp[M][M+1];
enum{SUS,CIV,OFF}; enum{IDLE,SURR,CUFF,DEAD};
struct A{float x,y;int type,st,hp;bool armed,aim,warned,hostile;float t,cd,stun,face,lx,ly,alert,give,hide,flash,walk,amp,ox,oy,die,var,panic,rel,shots,drop;};
std::vector<A> a;
float px,py,pa,health,t_flashfx,muzzle,yellcd,msgT,missionT;
int mag,mags,flashes,penalty,state=0; bool hold=false; char msg[160]="";
ISpVoice *vMe,*vNpc;
static const GUID C_V={0x96749377,0x3391,0x11D2,{0x9E,0xE3,0,0xC0,0x4F,0x79,0x73,0x96}};
static const GUID I_V={0x6C44DF74,0x72B9,0x4992,{0xA1,0xEC,0xEF,0x99,0x6E,0x04,0x22,0xD4}};
#include "vo.h"
#include <cstring>
HWAVEOUT ch[12];WAVEHDR hd[12];std::vector<short> buf[12];int nx=3;
void openAudio(){WAVEFORMATEX f={WAVE_FORMAT_PCM,1,24000,48000,2,16,0};for(int i=0;i<12;i++)waveOutOpen(&ch[i],WAVE_MAPPER,&f,0,0,0);}
void play(int c,const short*p,int n,float vol){if(!ch[c])return;waveOutReset(ch[c]);if(hd[c].dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(ch[c],&hd[c],sizeof hd[c]);
 buf[c].assign(n,0);for(int i=0;i<n;i++)buf[c][i]=(short)max(-32000.f,min(32000.f,p[i]*vol));hd[c]={};hd[c].lpData=(LPSTR)buf[c].data();hd[c].dwBufferLength=n*2;
 waveOutPrepareHeader(ch[c],&hd[c],sizeof hd[c]);waveOutWrite(ch[c],&hd[c],sizeof hd[c]);}
struct VQ{int i;DWORD t;};std::vector<VQ> vq;DWORD said[128];
void voice(int i){HRSRC r=FindResourceA(0,MAKEINTRESOURCEA(100+i),(LPCSTR)RT_RCDATA);if(!r)return;const char*d=(const char*)LockResource(LoadResource(0,r));
 play(0,(const short*)(d+44),(SizeofResource(0,r)-44)/2,1.3f);snprintf(msg,sizeof msg,"%s",LN[i]);msgT=3;}
void say(const char* s,int pitch=0,bool me=false){int n=sizeof LN/sizeof *LN;DWORD now=GetTickCount();
 for(int i=0;i<n;i++)if(!strcmp(s,LN[i])){if(now-said[i]<3000)return;said[i]=now;if(me){vq.clear();voice(i);}else if(vq.size()<3)vq.push_back({i,now});}}
void pump(){if(hd[0].lpData&&!(hd[0].dwFlags&WHDR_DONE))return;while(!vq.empty()){VQ v=vq.front();vq.erase(vq.begin());if(GetTickCount()-v.t<5000){voice(v.i);return;}}}
void bang(float len,float vol){static std::vector<short> s;s.assign((int)(24000*len),0); // reuse buffer, no alloc per soundfloat low=0;for(size_t i=0;i<s.size();i++){float e=expf(-7.f*i/s.size());low+=((rand()%2001-1000)-low)*.3f;s[i]=(short)(low*e*30);}
 play(nx,s.data(),s.size(),vol);nx=nx<11?nx+1:3;}
bool solid(int x,int y){return x<0||y<0||x>=M||y>=M||mp[y][x]=='#'||mp[y][x]=='D';}
// furniture: x,z,width,depth,type (0 bed,1 shelf,2 counter,3 sofa,4 wardrobe,5 tv,6 plant,7 desk,8 crates)
struct Fur{float x,z,w,d;int t;};
Fur FU[]={{1,1,1.4f,.28f,0},{4.72f,1,.28f,.9f,4},{6,1,1.6f,.28f,3},{8.6f,1,1.2f,.28f,1},{6,4.72f,.9f,.28f,5},{13,1,3.5f,.28f,2},{18.72f,1.2f,.28f,1.6f,2},{12,3.72f,1,.28f,6},
{1,9,1.5f,.28f,7},{4,9,2,.28f,1},{1,11.72f,1.2f,.28f,8},{12,9,2.2f,.28f,3},{16,9,1.8f,.28f,1},{18.72f,10,.28f,1.4f,5},{13,11.72f,2,.28f,2},{1,13,1.6f,.28f,0},{5,15.72f,1.6f,.28f,4},{1,15.72f,.5f,.28f,6},
{12,13,1.5f,.28f,8},{16.5f,13,1.8f,.28f,8},{18.72f,14.5f,.28f,1.2f,1},{13,15.72f,1.8f,.28f,8},{1,6,.5f,.28f,6},{18.5f,7.72f,.5f,.28f,6},{5,17,1.5f,.28f,3},{13,18.72f,1.2f,.28f,6}};
bool propBlocked(float,float); // defined with props[] below
bool blocked(float x,float y){const float r=.2f;
 if(solid(x-r,y-r)||solid(x+r,y-r)||solid(x-r,y+r)||solid(x+r,y+r))return true;
 for(auto&f:FU)if(x>f.x-r&&x<f.x+f.w+r&&y>f.z-r&&y<f.z+f.d+r)return true;return propBlocked(x,y);}
void slide(float&x,float&y,float dx,float dy){if(blocked(x,y)){x+=dx;y+=dy;return;}if(!blocked(x+dx,y))x+=dx;if(!blocked(x,y+dy))y+=dy;} // escape if spawned inside something
float dist(float x1,float y1,float x2,float y2){float dx=x2-x1,dy=y2-y1;return sqrtf(dx*dx+dy*dy);}
bool los(float x1,float y1,float x2,float y2){ // v12: DDA grid traversal, exact and faster than sampling
 int x=(int)floorf(x1),y=(int)floorf(y1),tx=(int)floorf(x2),ty=(int)floorf(y2);
 float dx=x2-x1,dy=y2-y1;int sx=dx>0?1:-1,sy=dy>0?1:-1;
 float tdx=dx?fabsf(1.f/dx):1e9f,tdy=dy?fabsf(1.f/dy):1e9f;
 float tmx=dx?(dx>0?x+1-x1:x1-x)*tdx:1e9f,tmy=dy?(dy>0?y+1-y1:y1-y)*tdy:1e9f;
 for(int i=0;i<64;i++){if(x==tx&&y==ty)return true;
  if(tmx<tmy){x+=sx;tmx+=tdx;}else{y+=sy;tmy+=tdy;}
  if(solid(x,y))return false;}
 return true;}
bool clearWay(float x,float y,float tx,float ty){int n=(int)(dist(x,y,tx,ty)*10)+1;for(int i=1;i<=n;i++)if(blocked(x+(tx-x)*i/n,y+(ty-y)*i/n))return false;return true;}
void walkTo(A&o,float tx,float ty,float sp){
 if(!clearWay(o.x,o.y,tx,ty)){int s=(int)o.y*M+(int)o.x,g=(int)ty*M+(int)tx;int from[M*M],q[M*M],h=0,n=0;for(int i=0;i<M*M;i++)from[i]=-1;q[n++]=g;from[g]=g;
  while(h<n&&from[s]<0){int c=q[h++];int d[4]={1,-1,M,-M};for(int k=0;k<4;k++){int e=c+d[k];if(e<0||e>=M*M||from[e]>=0||mp[e/M][e%M]=='#')continue;from[e]=c;q[n++]=e;}}
  if(from[s]<0)return;int c=s;for(int k=0;k<5&&c!=g;k++){int e=from[c];if(mp[e/M][e%M]=='D'){if(!k){mp[e/M][e%M]='.';bang(.15f,.5f);}break;}if(k&&!clearWay(o.x,o.y,e%M+.5f,e/M+.5f))break;c=e;}
  tx=c%M+.5f;ty=c/M+.5f;}
 float dx=tx-o.x,dy=ty-o.y,l=hypotf(dx,dy);if(l>.02f){float st=min(sp,l);slide(o.x,o.y,dx/l*st,dy/l*st);}
}
struct FX{float x,y,z,t;int k;};std::vector<FX> fx;
int frags=2,smokes=2,wh=0;float restrain=0;struct SM{float x,y,t;};std::vector<SM> sm;
bool smoked(float x1,float y1,float x2,float y2){for(auto&m:sm)for(int i=0;i<=10;i++){float dx=m.x-(x1+(x2-x1)*i/10),dy=m.y-(y1+(y2-y1)*i/10);if(dx*dx+dy*dy<1.21f)return true;}return false;}
int ammo[4]={30,15,0,8},semi=0;
extern float crouch;float jz=0,pumpT=0,meleeT=0,insT=0,slideZ=0,chZ=0,pumpZ=0;float eyeH(){return .83f-crouch*.3f+jz;}
struct Drop{float x,y;int w;};std::vector<Drop> drops;A* pen=0;float marker=0,spr=0,draw=0,moving=0;
int wpn=0,alt=15,taser=3,bm=0,bdx,bdy,bX,bY;float lean=0,hurt=0,reloadT=0,bt=0;
void cover(A&e,float sp){float best=99,tx=e.x,ty=e.y;for(int y=(int)e.y-3;y<=(int)e.y+3;y++)for(int x=(int)e.x-3;x<=(int)e.x+3;x++){if(solid(x,y))continue;float d=dist(e.x,e.y,x+.5f,y+.5f);if(d<best&&!los(x+.5f,y+.5f,e.lx,e.ly)){best=d;tx=x+.5f;ty=y+.5f;}}walkTo(e,tx,ty,sp);}
void breach(){for(float r=.5f;r<6;r+=.2f){int x=px+cosf(pa)*r,y=py+sinf(pa)*r;if(mp[y][x]=='#')return;if(mp[y][x]=='D'){bool ew=solid(x-1,y)&&solid(x+1,y);bX=x;bY=y;bdx=ew?0:(x+.5f>px?1:-1);bdy=ew?(y+.5f>py?1:-1):0;bm=1;bt=0;say("Stack up on that door.",0,true);return;}}}
void noise(){if(rand()%14==0)say("Oh god, help me!");for(auto&e:a)if(e.type==CIV&&dist(px,py,e.x,e.y)<10)e.panic=6;for(auto&e:a)if(e.type==SUS&&e.st==IDLE&&dist(px,py,e.x,e.y)<9){e.lx=px;e.ly=py;e.alert=8;}}
void mission(){static const char*H[M];static Fur HF[sizeof FU/sizeof*FU];static bool init=false;if(!init){init=true;memcpy(H,LEVEL,sizeof H);memcpy(HF,FU,sizeof HF);}
 static const char*WL[M]={"####################","#..................#","#..................#","#...####....####...#","#..................#","#..................#","#.......#..#.......#","#.......#..#.......#","#...#...#..#...#...#","#...#..........#...#","#...#..........#...#","#..................#","######D######D######","#.......#..........#","#.......D..........#","#.......#..........#","#####D###..###D#####","#..................#","#..................#","####################"};
 static const Fur WF[]={{1,1,2.4f,.28f,8},{9,1,2,.28f,8},{16,1,2.4f,.28f,8},{4,4,4,.28f,8},{12,4,4,.28f,8},{1,8,.28f,2,1},{18.72f,8,.28f,2,1},{10,13,3,.28f,8},{15,15.72f,3,.28f,8},{1,13,2,.28f,2}};
 memcpy(LEVEL,wh?WL:H,sizeof H);int i=0;for(auto&f:FU){Fur none={0,0,0,0,6};f=!wh?HF[i]:i<10?WF[i]:none;i++;}}
void reset(){mission();staticDirty=true;torch=false;
 for(int y=0;y<M;y++)strcpy(mp[y],LEVEL[y]);
 a.clear();px=9;py=18.5f;pa=-1.5708f;health=100;mag=30;mags=4;flashes=3;penalty=0;hold=false;missionT=0;t_flashfx=0;
 float sp[][3]={{2,2,SUS},{15,2,SUS},{3,10,SUS},{15,10,SUS},{3,14,SUS},{15,14,SUS},{8,2,SUS},{3,3,CIV},{17,7,CIV},{13,9,CIV},{14,15,CIV},{8,18,OFF},{10,18,OFF}};
 for(auto&s:sp){A n={s[0]+.5f,s[1]+.5f,(int)s[2],IDLE,100,s[2]!=CIV,false,false,false,0,0,0,0};
  if(n.type==OFF){n.x=s[0];n.y=s[1]+.5f;}
  if(n.type!=OFF)for(int q=0;q<500;q++){int x=1+rand()%18,y=1+rand()%15;if(mp[y][x]=='.'&&dist(x,y,9,18)>6&&!blocked(x+.5f,y+.5f)){n.x=x+.5f;n.y=y+.5f;break;}}
  n.hostile=n.type==SUS&&rand()%100<60;n.face=rand()%628*.01f;n.ox=n.x;n.oy=n.y;a.push_back(n);}
 fx.clear();wpn=0;mag=30;alt=15;taser=3;bm=0;reloadT=0;hurt=0;ammo[0]=30;ammo[1]=15;ammo[3]=8;semi=0;frags=2;smokes=2;restrain=0;sm.clear();drops.clear();vq.clear();draw=marker=jz=pumpT=meleeT=insT=0;
 {int i=0;for(auto&e:a){e.var=i++%(e.type==CIV?3:4);if(e.type==SUS&&e.var==1){e.hp=180;e.hostile=true;}}}
}
extern float pitch,crouch,kick;
void kill(A&e){e.st=DEAD;}
void yell(){
 if(yellcd>0)return;yellcd=1.6f;
 const char* L[]={"Police! Drop the weapon!","S W A T! Get on the ground!","Show me your hands!","Police! Do it now!"};
 say(L[rand()%4],-2,true);
 for(auto&e:a){if(e.type==OFF||e.st!=IDLE||dist(px,py,e.x,e.y)>8||!los(px,py,e.x,e.y))continue;
  e.warned=true;int c=e.type==CIV?85:(e.hostile?18:60);if(e.stun>0)c+=45;if(e.hp<(e.type==SUS&&e.var==1?180:100))c+=40;
  if(rand()%100<c){e.st=SURR;e.aim=false;e.give=0;say(e.type==CIV?"Please don't shoot!":"Okay, okay! I give up!",e.type==CIV?8:2);}}
}
void fireRay(){
 if(reloadT>0)return;
 if(wpn==2){if(!taser)return;taser--;kick=1;bang(.5f,.4f);say("Taser! Taser!",0,true);for(auto&e:a)if(e.type!=OFF&&e.st==IDLE&&dist(px,py,e.x,e.y)<4.5f&&fabsf(remainderf(atan2f(e.y-py,e.x-px)-pa,6.2832f))<.2f&&los(px,py,e.x,e.y)){e.st=SURR;e.aim=false;e.give=-1e9f;break;}return;}
 if(mag<=0){say("I'm empty, reload!",-2,true);return;}
 mag--;muzzle=.06f;kick=1;noise();bang(.22f,1);
 A* hit=0;float best=99,hz=0;
 for(auto&e:a){if(e.st==DEAD||e.type==OFF)continue;float d=dist(px,py,e.x,e.y),an=remainderf(atan2f(e.y-py,e.x-px)-pa,6.2832f);
  if(fabsf(an)<atanf(.25f/d)+.008f&&d<best&&los(px,py,e.x,e.y)){float z=eyeH()+tanf(pitch)*d;if(z>0&&z<(e.st==CUFF?.72f:.93f)){best=d;hit=&e;hz=z;}}}
 if(!hit){for(float d=.2f;d<20;d+=.02f){float x=px+cosf(pa)*d,y=py+sinf(pa)*d,z=eyeH()+tanf(pitch)*d;if(solid(x,y)||z<0||z>1.4f){fx.push_back({x,y,z,60,0});break;}}return;}
 for(int q=0,n=set.particles==0?4:9;q<n;q++)fx.push_back({hit->x+(rand()%20-10)*.008f,hit->y+(rand()%20-10)*.008f,hz+(rand()%20-10)*.008f,.35f,1});hit->hide=1.5f;hit->lx=px;hit->ly=py;hit->hp-=hz>.76f?200:wpn==3?25:(hit->type==SUS&&hit->var==1)?35:55;marker=.2f;
 if(hit==pen){}else if(hit->type!=SUS){penalty+=hit->type==CIV?35:25;say("Cease fire! That's a friendly!",0);}
 else if(hit->st!=IDLE){penalty+=30;say("He had surrendered! Check your fire!",0);}
 else if(!hit->aim&&!hit->warned){penalty+=15;say("Unauthorized use of force.",4);}
 pen=hit;if(hit->hp<=0){kill(*hit);if(hit->type==SUS)say("Suspect down.",-4);}
}
extern float ads;
void shoot(){
 if(reloadT>0||draw>0||spr>.5f||pumpT>0||meleeT>0)return;pen=0;insT=0;
 if(wpn!=2&&mag<=0){if(mags>0){mags--;reloadT=1.6f;say("Reloading, cover me!",0,true);}else say("I'm empty, reload!",0,true);return;}
 float ox=px,oy=py,oa=pa,op=pitch,cx=px-sinf(pa)*lean*.3f,cy=py+cosf(pa)*lean*.3f;if(!blocked(cx,cy)){px=cx;py=cy;} // fire from where the camera is
 float sp=(ads>.5f?.003f:.014f)+moving*.025f-crouch*.002f+(wpn==3?.05f:0);int n=wpn==3?7:1,m=mag;
 for(int i=0;i<n;i++){mag=99;pa=oa+(rand()%201-100)*.01f*sp;pitch=op+(rand()%201-100)*.01f*sp;fireRay();}
 px=ox;py=oy;pa=oa;pitch=op;if(wpn!=2){mag=m-1;if(wpn==3)pumpT=.5f;pitch=min(1.2f,pitch+(wpn==3?.06f:.011f)*(crouch>.5f?.5f:1)*(ads>.5f?.7f:1));pa+=(rand()%3-1)*.004f;fx.push_back({px-sinf(pa)*.12f+cosf(pa)*.25f,py+cosf(pa)*.12f+sinf(pa)*.25f,.75f-crouch*.3f,.4f,2});}
 if(wpn==3)for(float r=.3f;r<1.6f;r+=.2f){int x=px+cosf(pa)*r,y=py+sinf(pa)*r;if(mp[y][x]=='D'){mp[y][x]='.';say("Breaching! Breaching!",0,true);break;}}
}
void melee(){if(meleeT>0||reloadT>0)return;meleeT=.4f;bang(.1f,.5f);for(auto&e:a)if(e.type!=OFF&&e.st==IDLE&&dist(px,py,e.x,e.y)<1.1f&&fabsf(remainderf(atan2f(e.y-py,e.x-px)-pa,6.2832f))<.6f){e.stun=3;e.aim=false;e.t=0;e.hide=1.5f;marker=.2f;if(e.type==CIV)penalty+=10;if(rand()%100<55){e.st=SURR;e.give=0;}break;}}
void toss(int kind){int&n=kind?smokes:frags;if(!n)return;n--;float x=px,y=py;for(int i=0;i<28&&!solid(x+cosf(pa)*.2f,y+sinf(pa)*.2f);i++){x+=cosf(pa)*.2f;y+=sinf(pa)*.2f;}
 if(kind){sm.push_back({x,y,14});say("Smoke out!",0,true);return;}
 say("Frag out!",0,true);bang(1,1);noise();
 for(auto&e:a)if(e.st!=DEAD&&dist(x,y,e.x,e.y)<2.6f&&los(x,y,e.x,e.y)){e.hp-=150;if(e.hp<=0){kill(e);if(e.type!=SUS)penalty+=35;else if(!e.warned)penalty+=15;}}
 if(dist(x,y,px,py)<2.6f&&los(x,y,px,py)){health-=60;hurt=1;}
 for(int i=0,n=set.particles==0?24:set.particles==1?45:75;i<n;i++)fx.push_back({x+(rand()%100-50)*.012f,y+(rand()%100-50)*.012f,(rand()%100)*.01f,.35f,3});}
void use(){
 for(auto&e:a)if(e.st==SURR&&e.type!=OFF&&dist(px,py,e.x,e.y)<1.6f){e.st=CUFF;say(e.type==SUS?"Suspect in custody.":"Civilian secured.",-2,true);return;}
 for(float r=.4f;r<1.5f;r+=.2f){int x=px+cosf(pa)*r,y=py+sinf(pa)*r;if(mp[y][x]=='D'){mp[y][x]='.';bang(.18f,.6f);say("Door open. Moving in.",-2,true);return;}}
}
void flashbang(){
 if(!flashes)return;flashes--;float x=px,y=py;
 for(int i=0;i<30&&!solid(x+cosf(pa)*.2f,y+sinf(pa)*.2f);i++){x+=cosf(pa)*.2f;y+=sinf(pa)*.2f;}
 say("Flashbang out!",0,true);noise();bang(.8f,1);
 for(auto&e:a)if(e.type!=OFF&&dist(x,y,e.x,e.y)<5&&los(x,y,e.x,e.y)){e.stun=5;e.aim=false;e.t=0;}
 if(dist(x,y,px,py)<4&&los(x,y,px,py))t_flashfx=2;
}
extern float ads,bob;
void update(float dt){
 missionT+=dt;muzzle-=dt;yellcd-=dt;msgT-=dt;t_flashfx-=dt;
 auto k=[](int v){return (GetAsyncKeyState(v)&0x8000)!=0;};
 
 float f=k('W')-k('S'),s=k('D')-k('A'),sp=(k(VK_CONTROL)?1.f:k(VK_SHIFT)?3.f:1.9f)*dt;
 crouch+=((k(VK_CONTROL)?1:0)-crouch)*min(1.f,dt*10);ads+=((k(VK_RBUTTON)?1:0)-ads)*min(1.f,dt*12);kick=max(0.f,kick-dt*9);if(f||s)bob+=sp*6;
 static float fire=0;fire-=dt;static bool was=false;bool lb=k(VK_LBUTTON);if(lb&&fire<=0&&((wpn==0&&!semi)||!was)){shoot();fire=.11f;}was=lb;
 lean+=((k('X')?1:0)-(k('Q')?1:0)-lean)*min(1.f,dt*10);hurt-=dt;if(reloadT>0&&(reloadT-=dt)<=0)mag=wpn==3?8:wpn?15:30;
 moving+=((f||s?1.f:0)-moving)*min(1.f,dt*8);spr+=((k(VK_SHIFT)&&f>0?1:0)-spr)*min(1.f,dt*9);draw-=dt;marker-=dt;
 {static float vx=0,vy=0,vz=0,stam=1,sliT=0,step=0;static bool wasC=false;bool cr=k(VK_CONTROL),run=k(VK_SHIFT)&&f>0&&stam>.05f;
  if(cr&&!wasC&&run)sliT=.6f;wasC=cr;sliT-=dt;stam=max(0.f,min(1.f,stam+(run?-dt/7:dt/4)));
  float v=sliT>0?2.6f+sliT*3:cr?1.f:run?3.1f:1.9f,ln=f&&s?.7071f:1,q=min(1.f,dt*(sliT>0?3:11));
  vx+=((cosf(pa)*f-sinf(pa)*s)*ln*v-vx)*q;vy+=((sinf(pa)*f+cosf(pa)*s)*ln*v-vy)*q;float x0=px,y0=py;slide(px,py,vx*dt,vy*dt);
  if(k(VK_SPACE)&&jz<=0)vz=1.5f;vz-=6*dt;jz+=vz*dt;if(jz<=0){if(vz<-1)bang(.07f,.4f);jz=0;vz=0;}
  step+=dist(x0,y0,px,py);if(step>.65f&&jz<=0){step=0;bang(.045f,run?.3f:cr?.04f:.12f);if(run)for(auto&e:a)if(e.type==SUS&&dist(px,py,e.x,e.y)<4){e.lx=px;e.ly=py;e.alert=6;}}
  if(run)msgT=msgT;}
 pumpT-=dt;meleeT-=dt;insT-=dt;
 int left=0,off=0;
 for(auto&e:a){e.cd-=dt;e.stun-=dt;e.panic-=dt;e.rel-=dt;if(e.type!=OFF&&e.st==IDLE&&e.alert<=0)e.face+=sinf(missionT*.8f+e.cd)*dt*.6f;if(e.st==DEAD)continue;
  if(e.type==SUS&&e.st==SURR){e.give+=dt;bool seen=dist(px,py,e.x,e.y)<2.5f;for(auto&o:a)if(o.type==OFF&&o.st!=DEAD&&dist(o.x,o.y,e.x,e.y)<2.5f)seen=true;
   if(e.hostile&&!seen&&e.give>8){e.st=IDLE;e.t=0;e.warned=true;say("Changed my mind!");}}
  if(e.type==SUS&&e.st==IDLE){left++;
   if(e.stun>0){e.aim=false;continue;}
   A* tg=0;float bd=9;bool me=false;float d=dist(px,py,e.x,e.y);
   if(d<bd&&los(e.x,e.y,px,py)&&!smoked(e.x,e.y,px,py)){bd=d;me=true;}
   for(auto&o:a)if(o.type==OFF&&o.st!=DEAD&&dist(o.x,o.y,e.x,e.y)<bd&&los(e.x,e.y,o.x,o.y)){bd=dist(o.x,o.y,e.x,e.y);tg=&o;me=false;}
   e.flash-=dt;e.hide-=dt;if((me||tg)&&e.alert<=0){say(!e.hostile?"I'm not going back!":rand()%3==0?"Cops! They're here!":rand()%2?"Get out of my house!":"Back off or I shoot!");for(auto&o:a)if(o.type==SUS&&dist(o.x,o.y,e.x,e.y)<7){o.lx=px;o.ly=py;o.alert=8;}}
   if(e.hide>0&&e.hostile){e.aim=false;e.t=.6f;cover(e,2.f*dt);continue;}
   if(e.var==3&&d<3.5f&&e.t<1.2f)cover(e,2.6f*dt);
   if(me){e.lx=px;e.ly=py;e.alert=8;}else if(tg){e.lx=tg->x;e.ly=tg->y;e.alert=8;}
   if(!me&&!tg){e.t=0;e.aim=false;e.alert-=dt;if(e.hostile&&e.alert>0)walkTo(e,e.lx,e.ly,1.1f*dt);continue;}
   if(e.aim&&e.hostile){float an=atan2f(e.ly-e.y,e.lx-e.x),v=sinf(missionT*2.5f)*.6f*dt;slide(e.x,e.y,-sinf(an)*v,cosf(an)*v);}
   e.t+=dt;if(e.t>(e.hostile?.7f:2.2f))e.aim=true;
   if(e.t>(e.hostile?1.4f:3.8f)&&e.cd<=0&&e.rel<=0){e.cd=.6f+rand()%60*.01f;e.flash=.08f;bang(.2f,.7f);if((int)++e.shots%7==0)e.rel=2.2f;if(rand()%3==0)e.hide=1.8f;
    if(rand()%100<65-bd*5-(me?fabsf(lean)*20+crouch*10:0)){if(me){health-=e.var==2?30:e.var==1?22:18;hurt=.6f;say("I'm hit!");}else{tg->hp-=20;if(tg->hp<=0){kill(*tg);say("Officer down! Officer down!",3);}}}}
  }
  if(e.type==OFF){off++;e.flash-=dt;
   if(bm){float tx=bX+.5f+(bm==1?-bdx:bdx*2),ty=bY+.5f+(bm==1?-bdy:bdy*2);walkTo(e,tx,ty,2.6f*dt);}
   A*c=0;if(restrain>0||(!hold&&!bm))for(auto&s3:a)if(s3.type!=OFF&&s3.st==SURR&&dist(e.x,e.y,s3.x,s3.y)<(restrain>0?30:5)&&(restrain>0||los(e.x,e.y,s3.x,s3.y))){c=&s3;break;}
   if(c){if(dist(e.x,e.y,c->x,c->y)<1.45f){c->st=CUFF;say(c->type==SUS?"Suspect in custody.":"Civilian secured.",-6);}else walkTo(e,c->x,c->y,1.8f*dt);}
   else if(!bm&&!hold){float sd=off==1?.55f:-.55f,tx=px-cosf(pa)*.85f-sinf(pa)*sd,ty=py-sinf(pa)*.85f+cosf(pa)*sd;if(blocked(tx,ty)){tx=px;ty=py;}
    float d=dist(e.x,e.y,tx,ty);if(d>.3f&&dist(e.x,e.y,px,py)>.7f)walkTo(e,tx,ty,min(2.8f,d*2.5f)*dt);}
   for(auto&s2:a)if(s2.type==SUS&&s2.st==IDLE&&dist(e.x,e.y,s2.x,s2.y)<7&&los(e.x,e.y,s2.x,s2.y)&&e.cd<=0){
    e.cd=1.1f;
    if(s2.aim){e.flash=.08f;bang(.2f,.8f);if(rand()%100<60)s2.hp-=40;if(s2.hp<=0){kill(s2);say("Tango down.",-5);}}
    else if(!s2.warned){s2.warned=true;say("Police! Hands up!",-6);if(rand()%100<(s2.hostile?10:35))s2.st=SURR;}
    break;}
  }
 }
 {static float chat=8;chat-=dt;if(chat<=0){static const char*F[]={"Entry team, this is T O C. Perimeter is secure.","Be advised, civilians may be inside.","T O C, status check. Over.","Sniper team has no visual. Over.","Medics are standing by.","Copy all. Proceed with caution.","Copy that.","Stay sharp.","Check your corners.","Clear so far.","Watch that doorway."};say(F[rand()%11]);chat=11+rand()%10;}}
 restrain-=dt;for(auto&m:sm)m.t-=dt;sm.erase(std::remove_if(sm.begin(),sm.end(),[](SM&m){return m.t<=0;}),sm.end());
 fx.erase(std::remove_if(fx.begin(),fx.end(),[&](FX&f){return (f.t-=dt)<=0;}),fx.end());
 if(fx.size()>700)fx.erase(fx.begin(),fx.begin()+fx.size()-700); // particle cap
 if(bm){bt+=dt;int rdy=0;for(auto&e:a)if(e.type==OFF&&e.st!=DEAD&&dist(e.x,e.y,bX+.5f-bdx,bY+.5f-bdy)<1.5f)rdy++;
  if(bm==1&&(rdy>=2||bt>6)){mp[bY][bX]='.';say("Breaching! Breaching!");bang(.9f,1);float fxx=bX+.5f+bdx*1.5f,fyy=bY+.5f+bdy*1.5f;for(auto&e:a)if(e.type!=OFF&&dist(e.x,e.y,fxx,fyy)<4&&los(e.x,e.y,fxx,fyy)){e.stun=4;e.aim=false;e.t=0;}bm=2;bt=0;}
  else if(bm==2&&bt>5){bm=0;say("Room clear.");}}
 for(auto&e:a){float dx=e.x-e.ox,dy=e.y-e.oy,m=hypotf(dx,dy);e.ox=e.x;e.oy=e.y;if(m>.5f)m=0;e.amp+=(min(1.f,m/dt/1.4f)-e.amp)*min(1.f,dt*8);e.walk+=m*13;if(e.st==DEAD)e.die+=dt;if(e.type==SUS&&(e.st==DEAD||e.st==CUFF)&&!e.drop){e.drop=1;drops.push_back({e.x,e.y,(int)(&e-a.data())%2});}
  if(e.st==DEAD||e.st==CUFF)continue;float t=e.face;bool see=dist(px,py,e.x,e.y)<8&&los(e.x,e.y,px,py);
  if(e.type==OFF){t=m>.002f?atan2f(dy,dx):pa;for(auto&o:a)if(o.type==SUS&&o.st==IDLE&&dist(o.x,o.y,e.x,e.y)<7&&los(e.x,e.y,o.x,o.y)){t=atan2f(o.y-e.y,o.x-e.x);break;}}
  else if(e.st==SURR||(see&&e.alert>0))t=atan2f(py-e.y,px-e.x);else if(m>.002f)t=atan2f(dy,dx);
  e.face+=remainderf(t-e.face,6.2832f)*min(1.f,dt*7);
  if(e.st==IDLE){float ax=e.x-px,ay=e.y-py,d=hypotf(ax,ay);if(d<.45f&&d>.01f)slide(e.x,e.y,ax/d*(.45f-d),ay/d*(.45f-d));
   for(auto&o:a)if(&o!=&e&&o.st!=DEAD){ax=e.x-o.x;ay=e.y-o.y;d=hypotf(ax,ay);if(d<.4f&&d>.01f)slide(e.x,e.y,ax/d*(.4f-d)*.5f,ay/d*(.4f-d)*.5f);}}}
 for(size_t i=0;i<drops.size();i++)if(dist(px,py,drops[i].x,drops[i].y)<.6f){mags++;if(rand()%3==0&&frags<3)frags++;snprintf(msg,sizeof msg,"+1 magazine");msgT=2;bang(.08f,.5f);drops.erase(drops.begin()+i);break;}
 int loose=0;for(auto&e:a)if(e.st==SURR)loose++;
 if(health<=0){state=2;say("Officer down!",3);}
 else if(!left&&!loose){state=3;say("All suspects accounted for. Good work, team.",4);}
}
#include <GL/gl.h>
#include <GL/glu.h>
float pitch=0,kick=0,ads=0,bob=0,crouch=0;
GLuint prog,font;GLint uM,uE,uF,uQ,uT,uB,uLP,uLC,uLD,uLS,uFog;
GLuint cubeList,sphList[3],cylList[3],coneList,staticList[9];
bool staticDirty=true;int gCurMat=0,gBuildMat=-1,gLastMat=-99;DWORD gLastCol=0xFFFFFFFF;bool gBatch=false;
const char* VS="#version 120\nvarying vec3 p,n;varying vec4 c;void main(){vec4 w=gl_ModelViewMatrix*gl_Vertex;p=w.xyz;n=mat3(gl_ModelViewMatrix)*gl_Normal;c=gl_Color;gl_Position=gl_ProjectionMatrix*w;}";
const char* FS=R"(#version 120
varying vec3 p,n;varying vec4 c;
uniform float m,fl,ql,tm,br,fogD,ls;uniform vec3 eye,lp,lc,ld;
float h(vec2 q){vec3 a=fract(vec3(q.xyx)*.1031);a+=dot(a,a.yzx+33.33);return fract((a.x+a.y)*a.z);}
float ns(vec2 q){vec2 i=floor(q),f=fract(q);f=f*f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y);}
float fb(vec2 q){return ns(q)*.65+ns(q*2.7)*.35;}
void main(){vec3 N=normalize(n),b=c.rgb;vec2 qv=abs(N.y)>.5?p.xz:vec2(p.x+p.z,p.y);
float rough=.65;
if(m==1.){rough=.38;float r=floor(qv.y*7.);float plank=h(vec2(r,floor(qv.x*1.3+r*.37)));
 b*=.68+.34*plank+.18*ns(qv*vec2(6,60))+.08*ns(qv*vec2(90,8));
 if(fract(qv.y*7.)<.035||fract(qv.x*1.3+r*.37)<.02)b*=.45;}
if(m==2.){rough=.82;
 if(p.y<.45){b=vec3(.23,.29,.27)*(.8+.35*ns(qv*vec2(50,4))+.1*fb(qv*9.));if(fract(qv.x*5.)<.045)b*=.55;}
 else{b*=.92+.14*fb(qv*7.)+.05*ns(qv*70.);
  vec2 wp=vec2(fract(qv.x*2.),fract(qv.y*2.));if(min(wp.x,wp.y)<.03)b*=.88;
  if(fract(qv.x)<.015)b*=.8;}
 if(abs(p.y-.46)<.02||p.y<.05||p.y>1.32)b=vec3(.16,.11,.07)*(.85+.3*ns(qv*vec2(40,6)));}
if(m==8.){rough=.18;vec2 tt=floor(qv*3.);b*=(mod(tt.x+tt.y,2.)<1.?1.02:.7)+.05*ns(qv*36.);
 if(fract(qv.x*3.)<.035||fract(qv.y*3.)<.035)b*=.42;}
if(m==3.){rough=.5;b*=.72+.38*ns(qv*vec2(46,5))+.12*ns(qv*vec2(6,90));}
if(m==4.){rough=.95;b*=.82+.34*ns(qv*130.)+.1*fb(qv*16.);}
if(m==5.){rough=.9;b*=.9+.12*fb(qv*5.);if(fract(qv.x*2.)<.025||fract(qv.y*2.)<.025)b*=.55;}
if(m==0.){rough=.55;b*=.94+.1*ns(qv*90.);}
if(m==6.){float f=.96+.04*sin(tm*23.+p.x*7.+p.z*5.);gl_FragColor=vec4(b*br*f,c.a);return;}
vec3 V=eye-p;float e=length(V);vec3 Vd=m==7.?vec3(0.,0.,1.):V/max(e,.001);
vec3 col;
if(m==7.){vec3 L=normalize(vec3(-.4,.8,.5));
 float dif=max(dot(N,L),0.);float rim=pow(1.-max(dot(N,Vd),0.),3.)*.35;
 float sp=pow(max(dot(N,normalize(L+Vd)),0.),42.)*.35;
 col=b*(.32+.72*dif)+rim*vec3(.35,.45,.6)+sp+b*fl*vec3(1.,.72,.32);}
else{vec2 cl=floor((p.xz+N.xz*.06)/4.)*4.+2.;vec3 L=vec3(cl.x,1.3,cl.y)-p;float d=length(L);vec3 Ld=L/d;
 float shin=mix(90.,10.,rough);
 if(ql<.5){col=b*(.42+.8*max(dot(N,Ld),0.)/(1.+d*d*.3));}
 else{float lamp=max(dot(N,Ld),0.)*1.35/(1.+d*d*.42);
  vec3 amb=mix(vec3(.16,.14,.12),vec3(.3,.32,.36),N.y*.5+.5);
  float ao=abs(N.y)>.5?1.:.62+.38*smoothstep(0.,.4,p.y);
  ao*=.8+.2*(1.-smoothstep(1.1,1.45,p.y));
  float sp=pow(max(dot(N,normalize(Ld+Vd)),0.),shin)*(.22*(1.-rough)+.03)/(1.+d*.5);
  col=b*(amb+lamp*vec3(1.,.92,.78))*ao+sp*vec3(1.,.95,.85);
  if(ql>1.5){vec3 L2=normalize(vec3(-Ld.x,.55,-Ld.z));
   col+=b*max(dot(N,L2),0.)*.13*vec3(.75,.85,1.);
   col+=pow(1.-max(dot(N,Vd),0.),3.)*.07*vec3(.8,.88,1.)*ao;}}
 vec3 DL=lp-p;float dd=length(DL);vec3 DLd=DL/max(dd,.001);
 float spot=ls>0.?smoothstep(ls,ls+.09,dot(-DLd,ld)):1.;
 float att=spot/(1.+dd*dd*.55);
 col+=b*lc*max(dot(N,DLd),0.)*att;
 col+=lc*pow(max(dot(N,normalize(DLd+Vd)),0.),shin)*.12*att*(1.-rough);
 col+=b*fl*max(dot(N,Vd),0.)*1.6/(1.+e*e*.3)*vec3(1.,.7,.35);
 col=mix(col,vec3(.015,.02,.03),clamp((e-fogD)/12.,0.,1.));}
col*=br;
col=col/(col+.82)*1.32;
float lum=dot(col,vec3(.299,.587,.114));col=mix(vec3(lum),col,1.07);
gl_FragColor=vec4(pow(max(col,vec3(0.)),vec3(.88)),c.a);})";
typedef GLuint(APIENTRY*F0)(GLenum);typedef GLuint(APIENTRY*F1)();typedef void(APIENTRY*F2)(GLuint,GLsizei,const char**,const GLint*);
typedef void(APIENTRY*F3)(GLuint);typedef void(APIENTRY*F4)(GLuint,GLuint);typedef GLint(APIENTRY*F5)(GLuint,const char*);
typedef void(APIENTRY*F6)(GLint,GLfloat);typedef void(APIENTRY*F7)(GLint,GLfloat,GLfloat,GLfloat);typedef void(APIENTRY*F8)(GLuint,GLenum,GLint*);
F6 u1;F7 u3;F3 useP;
#define GP(T,n) T n=(T)wglGetProcAddress(#n)
typedef BOOL(APIENTRY*F9)(int);F9 swapInt=0;
void applyVSync(){if(swapInt)swapInt(set.vsync?1:0);}
void initGL(HDC dc){
 GP(F0,glCreateShader);GP(F1,glCreateProgram);GP(F2,glShaderSource);GP(F3,glCompileShader);GP(F4,glAttachShader);GP(F3,glLinkProgram);GP(F5,glGetUniformLocation);GP(F8,glGetProgramiv);
 u1=(F6)wglGetProcAddress("glUniform1f");u3=(F7)wglGetProcAddress("glUniform3f");useP=(F3)wglGetProcAddress("glUseProgram");
 if(glCreateShader&&useP){prog=glCreateProgram();const char* s[2]={VS,FS};for(int i=0;i<2;i++){GLuint h=glCreateShader(i?0x8B30:0x8B31);glShaderSource(h,1,&s[i],0);glCompileShader(h);glAttachShader(prog,h);}
  glLinkProgram(prog);GLint ok=0;glGetProgramiv(prog,0x8B82,&ok);if(!ok)prog=0;else{uM=glGetUniformLocation(prog,"m");uF=glGetUniformLocation(prog,"fl");uE=glGetUniformLocation(prog,"eye");
  uQ=glGetUniformLocation(prog,"ql");uT=glGetUniformLocation(prog,"tm");uB=glGetUniformLocation(prog,"br");uLP=glGetUniformLocation(prog,"lp");
  uLC=glGetUniformLocation(prog,"lc");uLD=glGetUniformLocation(prog,"ld");uLS=glGetUniformLocation(prog,"ls");uFog=glGetUniformLocation(prog,"fogD");}}
 swapInt=(F9)wglGetProcAddress("wglSwapIntervalEXT");applyVSync();
 if(set.msaa)glEnable(0x809D); // GL_MULTISAMPLE
 // v12: prebuilt unit geometry, scaled per draw (no more GLU tessellation per ball/limb)
 cubeList=glGenLists(1);glNewList(cubeList,GL_COMPILE);glBegin(GL_QUADS);
 {static const float F[6][4][3]={{{1,-1,1},{1,-1,-1},{1,1,-1},{1,1,1}},{{-1,-1,-1},{-1,-1,1},{-1,1,1},{-1,1,-1}},
  {{-1,1,1},{1,1,1},{1,1,-1},{-1,1,-1}},{{-1,-1,-1},{1,-1,-1},{1,-1,1},{-1,-1,1}},
  {{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}},{{1,-1,-1},{-1,-1,-1},{-1,1,-1},{1,1,-1}}};
  static const float N[6][3]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
  for(int f=0;f<6;f++){glNormal3fv(N[f]);for(int k=0;k<4;k++)glVertex3fv(F[f][k]);}}
 glEnd();glEndList();
 {GLUquadric*qq=gluNewQuadric();int sg[3][2]={{9,7},{15,11},{24,18}};
  for(int i=0;i<3;i++){sphList[i]=glGenLists(1);glNewList(sphList[i],GL_COMPILE);gluSphere(qq,1,sg[i][0],sg[i][1]);glEndList();
   cylList[i]=glGenLists(1);glNewList(cylList[i],GL_COMPILE);gluCylinder(qq,1,.8,1,sg[i][0],1);glEndList();}
  coneList=glGenLists(1);glNewList(coneList,GL_COMPILE);gluCylinder(qq,1,.22,1,18,1);glEndList();gluDeleteQuadric(qq);}
 for(int i=0;i<9;i++)staticList[i]=glGenLists(1);
 font=glGenLists(128);SelectObject(dc,CreateFontA(-18,0,0,0,FW_BOLD,0,0,0,0,0,0,ANTIALIASED_QUALITY,0,"Consolas"));wglUseFontBitmapsA(dc,0,128,font);
}
void mat(int m){gCurMat=m;if(prog&&gBuildMat<0&&m!=gLastMat){u1(uM,(float)m);gLastMat=m;}} // cached uniform
void col(DWORD c){if(gBuildMat<0&&c==gLastCol)return;gLastCol=c;glColor3ub(c>>16,(c>>8)&255,c&255);} // cached colour
bool skipMat(){return gBuildMat>=0&&gCurMat!=gBuildMat;} // building one material's display list
void box(float x,float y,float z,float w,float h,float d,DWORD c){ // centre, size
 if(skipMat())return;col(c);glPushMatrix();glTranslatef(x,y,z);glScalef(w/2,h/2,d/2);glCallList(cubeList);glPopMatrix();}
void ball(float x,float y,float z,float r,DWORD c){
 if(skipMat())return;col(c);glPushMatrix();glTranslatef(x,y,z);glScalef(r,r,r);glCallList(sphList[set.detail]);glPopMatrix();}
void ballLow(float x,float y,float z,float r,DWORD c){ // smoke etc: always cheapest sphere
 col(c);glPushMatrix();glTranslatef(x,y,z);glScalef(r,r,r);glCallList(sphList[0]);glPopMatrix();}
void limb(float x1,float y1,float z1,float x2,float y2,float z2,float r,DWORD c){ // tapered tube
 if(skipMat())return;float dx=x2-x1,dy=y2-y1,dz=z2-z1,l=sqrtf(dx*dx+dy*dy+dz*dz);
 if(l<1e-4f){ball(x1,y1,z1,r,c);return;}col(c);
 glPushMatrix();glTranslatef(x1,y1,z1);float cz=dz/l;cz=cz<-1?-1:cz>1?1:cz;
 glRotatef(acosf(cz)*57.2958f,-dy,dx+1e-5f,0);glScalef(r,r,l);glCallList(cylList[set.detail]);glPopMatrix();
 ball(x1,y1,z1,r,c);ball(x2,y2,z2,r*.8f,c);}
void blobShadow(float x,float z,float w,float d,float alpha){ // caller sets blend + depthMask off, mat(0)
 glColor4f(0,0,0,alpha);gLastCol=0xFFFFFFFF;glPushMatrix();glTranslatef(x,.006f,z);glScalef(w/2,.003f,d/2);glCallList(cubeList);glPopMatrix();}
struct Prop{float x,y;int t;};
Prop props[]={{1.4f,1.4f,0},{4.5f,3.5f,2},{15,3,1},{18.4f,1.4f,2},{1.5f,9.5f,1},{6,11.5f,0},{18.4f,11.4f,2},{13,11,1},{1.4f,15.5f,2},{5.5f,13.4f,1},{13,14,0},{18.4f,15.5f,2},{2,17.6f,2},{17,6,0},{6,6.4f,2}};
bool propBlocked(float x,float y){for(auto&p:props){float hx=p.t==1?.42f:p.t==0?.34f:.2f,hy=p.t==1?.2f:p.t==0?.24f:.2f;
 if(fabsf(x-p.x)<hx+.18f&&fabsf(y-p.y)<hy+.18f)return true;}return false;}
void prop(const Prop&p){
 glPushMatrix();glTranslatef(p.x,0,p.y);mat(3);
 if(p.t==0){box(0,.38f,0,.6f,.04f,.4f,0x8a5a32);for(int i=0;i<4;i++)box(i&1?.26f:-.26f,.18f,i&2?.16f:-.16f,.04f,.36f,.04f,0x4a3020);
  box(.1f,.43f,0,.06f,.07f,.06f,0x2f6b45);mat(0);box(-.12f,.41f,.05f,.18f,.015f,.12f,0xd8d4c8);}
 if(p.t==1){mat(4);box(0,.14f,0,.66f,.16f,.3f,0x6b2f2a);box(0,.34f,-.13f,.66f,.3f,.09f,0x732f2a);box(-.36f,.22f,0,.09f,.3f,.32f,0x5c2723);box(.36f,.22f,0,.09f,.3f,.32f,0x5c2723);box(-.16f,.24f,.02f,.3f,.06f,.24f,0x80403a);box(.16f,.24f,.02f,.3f,.06f,.24f,0x80403a);}
 if(p.t==2){box(0,.17f,0,.34f,.34f,.34f,0xa4773f);box(0,.17f,0,.36f,.05f,.36f,0x6e4c28);box(.04f,.45f,0,.24f,.22f,.24f,0x96692f);}
 glPopMatrix();}
void hand(float x,float y,float z,float s,DWORD c){box(x,y,z,.034f,.044f,.05f,c);for(int i=0;i<4;i++)box(x+s*.02f,y+.017f-i*.012f,z+.01f,.016f,.01f,.046f,c);box(x-s*.018f,y+.026f,z,.012f,.012f,.04f,c);}
float magY=0;
void gunModel(int t){ // +z is forward
 DWORD dk=0x191b1e,md=0x2e3237,lt=0x50555c;
 if(t==3){box(0,0,0,.05f,.072f,.2f,md);limb(0,.02f,.1f,0,.02f,.5f,.015f,dk);limb(0,-.018f,.1f,0,-.018f,.42f,.016f,md);box(0,-.018f,.22f-pumpZ,.052f,.048f,.12f,0x5a3418);for(int i=0;i<4;i++)box(0,-.018f,.18f+i*.027f-pumpZ,.056f,.05f,.008f,0x3a200c);
  box(0,.045f,.49f,.008f,.016f,.012f,0xd0a040);box(0,-.06f,-.08f,.034f,.08f,.042f,dk);box(0,-.02f,-.2f,.042f,.07f,.16f,0x5a3418);box(0,-.025f,-.29f,.048f,.1f,.02f,0x0a0a0a);for(int i=0;i<4;i++)box(-.031f,0,-.07f+i*.035f,.012f,.018f,.026f,0xc02818);return;}
 if(t){DWORD c=t==2?0xd8b020:md;box(0,.012f,.03f-slideZ,.034f,.042f,.19f,c);box(0,-.018f,.02f,.03f,.022f,.16f,dk);for(int i=0;i<5;i++)box(0,.014f,-.055f+i*.01f,.037f,.034f,.004f,dk);
  box(0,-.055f,-.045f,.032f,.065f,.046f,dk);box(0,-.1f,-.058f,.033f,.04f,.05f,md);box(0,-.05f,.012f,.008f,.006f,.06f,dk);box(0,-.038f,0,.006f,.022f,.006f,lt);
  box(0,.038f,.115f,.006f,.01f,.008f,lt);box(-.01f,.038f,-.055f,.007f,.01f,.008f,dk);box(.01f,.038f,-.055f,.007f,.01f,.008f,dk);limb(0,.012f,.12f,0,.012f,.135f,.008f,0x050505);return;}
 box(0,0,0,.048f,.07f,.24f,md);box(0,.042f,.07f,.03f,.012f,.4f,dk);for(int i=0;i<14;i++)box(0,.05f,-.1f+i*.028f,.032f,.006f,.012f,md);
 box(0,.004f,.22f,.052f,.056f,.2f,dk);for(int i=0;i<5;i++){box(0,.004f,.15f+i*.036f,.054f,.016f,.018f,lt);}
 limb(0,.01f,.31f,0,.01f,.46f,.011f,dk);box(0,.01f,.475f,.028f,.028f,.045f,md);box(0,.01f,.475f,.03f,.008f,.012f,0x050505);box(0,.062f,.3f,.008f,.026f,.014f,dk);
 box(-.02f,.075f,0,.008f,.05f,.06f,dk);box(.02f,.075f,0,.008f,.05f,.06f,dk);box(0,.1f,0,.048f,.008f,.062f,dk);box(0,.055f,0,.044f,.01f,.07f,md);
 for(int i=0;i<4;i++)box(0,-.055f-i*.028f-magY,.06f+i*i*.004f,.03f,.032f,.055f,i%2?dk:md);
 box(0,-.055f,-.072f,.032f,.05f,.038f,dk);box(0,-.098f,-.088f,.033f,.045f,.04f,dk);box(0,-.052f,-.022f,.012f,.006f,.062f,md);box(0,-.04f,-.035f,.006f,.022f,.006f,lt);
 limb(0,.008f,-.12f,0,.008f,-.22f,.015f,md);box(0,-.012f,-.235f,.04f,.075f,.09f,dk);box(0,-.016f,-.288f,.046f,.1f,.018f,0x0a0a0a);box(0,.038f,-.115f-chZ,.064f,.01f,.016f,lt);box(-.025f,.01f,.035f,.003f,.022f,.065f,lt);}
void arm(float s,float x,float y,float z,DWORD sl,DWORD sk){float sx=s*.13f,ex=(sx+x)/2+s*.06f,ey=(.7f+y)/2-.065f,ez=z/2-.02f;limb(sx,.7f,0,ex,ey,ez,.043f,sl);limb(ex,ey,ez,x,y,z-.02f,.032f,sl);box(ex,ey,ez,.05f,.05f,.05f,sl);}
void furniture(){for(auto&f:FU){bool side=f.d>f.w;float L=side?f.d:f.w,D=side?f.w:f.d;glPushMatrix();glTranslatef(f.x+f.w/2,0,f.z+f.d/2);
 bool back=side?f.x>10:f.z-floorf(f.z)>.5f;glRotatef(side?(back?-90:90):(back?180:0),0,1,0); // local -z is the wall
 int t=f.t;mat(3);
 if(t==0){box(0,.1f,0,L,.12f,D,0x4a3020);mat(4);box(0,.19f,0,L-.05f,.08f,D-.02f,0xd8d4cc);box(.14f,.235f,0,L-.4f,.03f,D,0x35507a);box(-L/2+.17f,.26f,0,.22f,.07f,D-.08f,0xf0ece4);mat(3);box(-L/2,.25f,0,.05f,.5f,D,0x4a3020);}
 if(t==1){box(0,.48f,-D/2+.02f,L,.96f,.04f,0x3c2718);for(int i=0;i<5;i++){mat(3);box(0,.02f+i*.23f,0,L,.03f,D,0x6b4428);if(i<4){mat(0);for(float x=-L/2+.07f;x<L/2-.05f;x+=(set.detail==0?.1f:.055f)){int h=(int)(x*97+i*31)&7;box(x,.04f+i*.23f+.05f+h*.008f,.01f,.04f,.1f+h*.016f,D*.7f,h<2?0x8a3030:h<4?0x2f5a7a:h<6?0x3f6b45:0xb8a878);}}}}
 if(t==2){box(0,.2f,0,L,.4f,D,0xd8d6d0);mat(0);box(0,.415f,0,L+.02f,.035f,D+.02f,0x2a2c30);for(float x=-L/2+.2f;x<L/2;x+=.4f){box(x+.18f,.2f,D/2,.006f,.36f,.008f,0x777777);box(x+.12f,.3f,D/2+.01f,.015f,.07f,.015f,0x999999);}
  box(-L/4,.44f,0,.28f,.012f,.18f,0x8a9096);limb(-L/4,.43f,-.1f,-L/4,.54f,-.04f,.012f,0xb0b6bc);mat(3);box(0,.92f,-.05f,L,.34f,D-.1f,0xc8c4ba);}
 if(t==3){mat(4);box(0,.11f,0,L,.16f,D,0x5a2a28);box(0,.3f,-D/2+.05f,L,.3f,.1f,0x6b302c);for(int s=-1;s<=1;s+=2)box(s*(L/2-.05f),.22f,0,.1f,.22f,D,0x4e2422);for(int i=0;i<3;i++)box(-L/3+i*L/3,.215f,.02f,L/3-.04f,.06f,D-.08f,0x7a3a34);box(-L/4,.31f,-.02f,.2f,.14f,.06f,0xc8a85a);}
 if(t==4){box(0,.55f,0,L,1.1f,D,0x5c3a22);mat(0);box(0,.55f,D/2,.008f,1.02f,.008f,0x2a1a0e);for(int s=-1;s<=1;s+=2)box(s*.05f,.58f,D/2+.012f,.018f,.12f,.018f,0xd0b060);}
 if(t==5){box(0,.14f,0,L,.26f,D,0x2c2018);mat(0);box(0,.53f,-.04f,L*.85f,.44f,.03f,0x0a0a0c);mat(6);box(0,.53f,-.022f,L*.79f,.38f,.008f,0x1c2c44);box(L*.3f,.2f,D/2,.02f,.012f,.008f,0x30ff60);}
 if(t==6){mat(0);limb(0,0,0,0,.2f,0,.1f,0x8a4a30);limb(0,.2f,0,0,.45f,0,.015f,0x3a2a18);for(int i=0,n=set.detail==0?8:set.detail==1?14:20;i<n;i++)ball(sinf(i*2.4f)*.11f,.34f+i*.31f/n,cosf(i*2.4f)*.09f,.062f,i%2?0x2f6b35:0x3d8044);}
 if(t==7){box(0,.37f,0,L,.04f,D,0x8a5a32);for(int s=-1;s<=1;s+=2)box(s*(L/2-.04f),.18f,0,.05f,.36f,D-.04f,0x4a3020);mat(0);box(0,.5f,-.05f,.36f,.22f,.02f,0x101012);mat(6);box(0,.5f,-.036f,.32f,.18f,.005f,0x3a78b0);mat(0);box(0,.395f,.07f,.3f,.012f,.09f,0x222222);box(L/3,.43f,0,.05f,.08f,.05f,0xc04030);}
 if(t==8){for(float x=-L/2+.2f;x<L/2;x+=.42f){mat(3);box(x,.18f,0,.38f,.36f,D,0xa4773f);box(x,.18f,0,.4f,.05f,D+.01f,0x6e4c28);if((int)(x*10)&1)box(x+.03f,.49f,0,.26f,.26f,D-.04f,0x96692f);}}
 glPopMatrix();}
 // framed pictures and night windows
 for(int x=3;x<18;x+=4){mat(0);if(mp[5][x]=='#')box(x+.5f,.82f,6.02f,.55f,.38f,.03f,0x2a1a0e);mat(4);if(mp[5][x]=='#')box(x+.5f,.82f,6.04f,.47f,.3f,.01f,x%8<4?0x6a8a9a:0xa8784a);
  mat(0);box(x+.5f,.85f,18.98f,.8f,.55f,.03f,0xd8d4cc);mat(6);box(x+.5f,.85f,18.96f,.72f,.47f,.01f,0x1a2a4a);mat(0);box(x+.5f,.85f,18.95f,.02f,.47f,.01f,0xd8d4cc);}
}
void human(const A&e){
 bool off=e.type==OFF,civ=e.type==CIV,down=e.st==DEAD,kneel=e.st==CUFF,up=e.st==SURR,armed=e.armed&&e.st==IDLE,aim=e.aim||(off&&e.flash>-1.5f),rifle=off||(&e-a.data())%2==0;
 DWORD shirt=off?0x2a3444:civ?0x3a6ea5:(&e-a.data())%3?0x4a4e3a:0x5a3030,pants=off?0x232b35:civ?0x4a5568:0x2e3038,skin=0xc89572,glove=off?0x8a7350:skin;
 glPushMatrix();glTranslatef(e.x,0,e.y);glRotatef(90-e.face*57.2958f,0,1,0);
 if(down){float k=min(1.f,e.die*2.2f);k*=k;glTranslatef(0,.08f*k,.1f*k);glRotatef(-90*k,1,0,0);}
 bool cower=civ&&e.panic>0&&e.st==IDLE,old=civ&&e.var==1,fem=civ&&e.var==0,worker=civ&&e.var==2,heavy=!off&&!civ&&e.var==1;
 if(cower)kneel=true;if(worker)shirt=0xe07818;if(fem)shirt=0x8a3a6a;if(old)shirt=0x6a6a55;{float h=heavy?1.07f:fem?.93f:old?.95f:1,w=heavy?1.18f:fem?.9f:1;glScalef(w,h,w);}
 float amp=down||kneel?0:e.amp,bobv=-fabsf(cosf(e.walk))*.018f*amp+sinf(missionT*2+e.x)*.003f;mat(4);
 for(int s=-1;s<=1;s+=2){float x=s*.065f,p=e.walk+(s>0?0:3.14159f),sz=sinf(p)*.13f*amp,lf=max(0.f,cosf(p))*.08f*amp;
  if(kneel){limb(x,.27f,0,x,.05f,.09f,.056f,pants);limb(x,.05f,.09f,x,.05f,-.15f,.044f,pants);box(x,.05f,-.18f,.08f,.09f,.07f,0x121212);continue;}
  float kx=x,ky=.265f+lf*.3f,kz=sz*.6f+lf*.6f+.012f,fy=.055f+lf,ax=x+s*.012f;
  limb(x,.47f+bobv,0,kx,ky,kz,.057f,pants);limb(kx,ky,kz,ax,fy,sz,.042f,pants);box(ax,fy+.01f,sz,.075f,.06f,.08f,0x141414);box(ax,fy-.022f,sz+.035f,.082f,.042f,.15f,0x101010);box(ax,fy-.046f,sz+.035f,.088f,.012f,.16f,0x2a2a2a);
  if(off){box(kx,ky,kz+.052f,.075f,.07f,.028f,0x0e0e0e);box(x+s*.055f,.36f,sz*.3f,.028f,.09f,.075f,0x1a2028);}}
 glTranslatef(0,(kneel?-.2f:0)+bobv,0);glTranslatef(0,.47f,0);glRotatef(amp*7+(aim&&armed?4:0)+(old?13:0)+(cower?22:0)-(e.hide>1.2f&&!down?16:0),1,0,0);glTranslatef(0,-.47f,0);
 glPushMatrix();glScalef(1,1,.64f);limb(0,.49f,0,0,.58f,0,.092f,pants);limb(0,.57f,0,0,.68f,0,.108f,shirt);glPopMatrix();limb(-.11f,.7f,0,.11f,.7f,0,.05f,shirt);
 box(0,.49f,0,.21f,.035f,.14f,0x161210);box(0,.49f,.072f,.035f,.028f,.008f,0x999999);
 if(off){box(0,.625f,.005f,.215f,.175f,.165f,0x141a21);for(int r=0;r<3;r++)box(0,.67f-r*.028f,.09f,.17f,.008f,.006f,0x2c3742);
  for(int i=-1;i<=1;i++){box(i*.064f,.55f,.096f,.052f,.085f,.034f,0x222a33);box(i*.064f,.585f,.114f,.052f,.014f,.008f,0x3a4450);}
  box(0,.685f,.095f,.11f,.03f,.008f,0xe8e8e8);box(0,.63f,-.11f,.17f,.19f,.07f,0x1c232c);box(-.085f,.7f,.085f,.032f,.065f,.032f,0x0b0b0b);limb(-.1f,.73f,-.09f,-.11f,.95f,-.11f,.004f,0x111111);
  for(int s=-1;s<=1;s+=2){ball(s*.135f,.71f,0,.05f,0x171d25);box(s*.075f,.72f,.01f,.035f,.02f,.17f,0x10151b);}}
 else if(civ){box(0,.72f,.055f,.07f,.025f,.02f,0xdddddd);for(int i=0;i<4;i++)box(0,.68f-i*.035f,.072f,.01f,.01f,.006f,0xdddddd);}
 else{box(0,.6f,.071f,.01f,.2f,.006f,0x999999);box(0,.56f,.068f,.13f,.05f,.012f,0x2a2a2a);ball(0,.735f,-.065f,.068f,shirt);}
 limb(0,.72f,0,0,.775f,.005f,.033f,skin);
 if(armed){float q=e.rel>0?34+sinf(e.rel*9)*6:(aim?0:rifle?36.f:52.f),c=cosf(q/57.3f),sn=sinf(q/57.3f),gx=rifle?-.05f:0,offz=(rifle?.2f:.25f)-(e.flash>0?.035f:0);
  glPushMatrix();glTranslatef(gx,.685f,.05f);glRotatef(q,1,0,0);glTranslatef(0,0,offz);glScalef(.75f,.75f,.75f);mat(0);gunModel(rifle?0:1);
  if(e.flash>0){mat(6);ball(0,.01f,rifle?.53f:.16f,.045f,0xffd060);}glPopMatrix();mat(4);
  for(int s=-1;s<=1;s+=2){float yg=rifle?(s<0?-.062f:-.035f):-.048f,zg=offz+(rifle?(s<0?-.056f:.14f):-.04f),x=gx+(rifle?0:s*.016f),y=.685f+yg*c-zg*sn,z=.05f+yg*sn+zg*c;if(e.rel>0&&s>0)y-=fabsf(sinf(e.rel*4))*.1f;arm((float)s,x,y,z,shirt,skin);hand(x,y,z,(float)s,glove);}}
 else for(int s=-1;s<=1;s+=2){float sw=sinf(e.walk+(s>0?3.14159f:0))*amp,x=s*.165f,y=.43f,z=.02f+sw*.12f;
  if(cower){x=s*.07f;y=.87f;z=.02f;}else if(up){x=s*.2f;y=.91f;z=.03f;}else if(kneel){x=s*.025f;y=.48f;z=-.12f;}arm((float)s,x,y,z,shirt,skin);hand(x,y,z,(float)s,glove);}
 mat(0);glPushMatrix();glTranslatef(0,.835f,.008f);glScalef(.92f,1.12f,1);ball(0,0,0,.067f,skin);glPopMatrix();
 for(int s=-1;s<=1;s+=2){box(s*.025f,.845f,.071f,.018f,.01f,.008f,0xeeeeee);box(s*.025f,.845f,.076f,.008f,.008f,.004f,0x221a12);box(s*.026f,.861f,.072f,.028f,.007f,.008f,0x2a1c14);ball(s*.064f,.835f,0,.014f,skin);}
 limb(0,.845f,.07f,0,.82f,.083f,.008f,0xbd8a66);box(0,.798f,.068f,.032f,.007f,.008f,0x7a443c);
 if(off){glPushMatrix();glTranslatef(0,.875f,-.006f);glScalef(1,.82f,1.08f);ball(0,0,0,.08f,0x1d242e);glPopMatrix();box(0,.9f,.078f,.04f,.03f,.018f,0x0b0b0b);box(0,.872f,.074f,.115f,.022f,.022f,0x4f7d99);
  for(int s=-1;s<=1;s+=2){box(s*.074f,.84f,-.005f,.022f,.052f,.042f,0x10141a);box(s*.056f,.805f,.025f,.007f,.06f,.008f,0x10141a);}}
 else{glPushMatrix();glTranslatef(0,.868f,-.012f);glScalef(1,.85f,1.02f);ball(0,0,0,.07f,0x241810);glPopMatrix();if(!civ){glPushMatrix();glTranslatef(0,.805f,.022f);glScalef(1,.75f,1);ball(0,0,0,.057f,0x33271f);glPopMatrix();glPushMatrix();glTranslatef(0,.885f,-.004f);glScalef(1,.7f,1.05f);ball(0,0,0,.074f,0x20242c);glPopMatrix();}}
 if(heavy){box(0,.62f,0,.24f,.21f,.18f,0x3a3a2c);for(int i=-1;i<=1;i++)box(i*.065f,.56f,.1f,.052f,.09f,.035f,0x26261c);glPushMatrix();glTranslatef(0,.875f,0);glScalef(1,.8f,1.06f);ball(0,0,0,.083f,0x3f4a32);glPopMatrix();}
 if(!off&&!civ&&e.var==2){box(0,.803f,.06f,.11f,.055f,.035f,0xa01818);box(0,.6f,0,.235f,.03f,.17f,0x3a2414);for(int i=0;i<5;i++)box(-.08f+i*.04f,.6f,.09f,.016f,.045f,.012f,0xc02020);}
 if(!off&&!civ&&e.var==3){box(0,.91f,0,.135f,.035f,.14f,0x8a1c1c);box(0,.9f,.085f,.1f,.012f,.06f,0x8a1c1c);}
 if(fem){box(0,.8f,-.06f,.14f,.18f,.045f,0x3a1c0c);for(int s=-1;s<=1;s+=2)box(s*.066f,.82f,-.01f,.022f,.13f,.07f,0x3a1c0c);box(0,.47f,0,.2f,.1f,.145f,0x8a3a6a);}
 if(old){ball(0,.885f,-.02f,.062f,0xc8c8c4);box(0,.79f,.064f,.05f,.012f,.008f,0xd0d0cc);}
 if(worker){box(0,.64f,.098f,.19f,.02f,.008f,0xf0e040);box(0,.58f,.098f,.19f,.02f,.008f,0xf0e040);ball(0,.895f,0,.066f,0xf0c020);}
 glPopMatrix();}
void viewmodel(int ww,int wh){
 glClear(GL_DEPTH_BUFFER_BIT);glMatrixMode(GL_PROJECTION);glLoadIdentity();gluPerspective(55,(double)ww/wh,.02,10);glMatrixMode(GL_MODELVIEW);glLoadIdentity();mat(7);
 glTranslatef(.17f*(1-ads)+sinf(bob)*.007f*(1-ads),-.162f+ads*.097f+(wpn?.035f*(1-ads):0)+fabsf(cosf(bob))*.006f*(1-ads),-.52f+kick*.05f);glRotatef(kick*5,1,0,0);
 static float lp=0,sx=0,lpt=0,sy=0;sx=max(-.05f,min(.05f,sx*.82f+remainderf(pa-lp,6.2832f)*.12f));sy=max(-.04f,min(.04f,sy*.82f+(pitch-lpt)*.12f));lp=pa;lpt=pitch;
 glTranslatef(-sx*(1-ads*.7f),-sy-max(0.f,draw)*.7f-spr*.05f,0);glRotatef(spr*42,0,1,0);glRotatef(-spr*18,1,0,0);
 if(reloadT>0){float q=sinf(reloadT/1.6f*3.14159f);glTranslatef(0,-.12f*q,0);glRotatef(35*q,0,0,1);}
 if(meleeT>0){float q=sinf(meleeT/.4f*3.14159f);glTranslatef(-.12f*q,.04f*q,-.22f*q);glRotatef(50*q,0,1,0);}
 if(insT>0){float q=min(1.f,min(insT,2-insT)*3);glTranslatef(-.08f*q,.05f*q,0);glRotatef((55+sinf(insT*4)*20)*q,0,0,1);glRotatef(30*q,0,1,0);}
 glTranslatef(0,sinf(missionT*1.7f)*.003f*(1-ads),0);
 glRotatef(180+3*(1-ads),0,1,0);glScalef(.85f,.85f,.85f);float t=reloadT>0?1-reloadT/1.6f:0;magY=t>.2f&&t<.7f?(.25f-fabsf(t-.45f))*.9f:0;chZ=t>.78f&&wpn==0?sinf((t-.78f)/.22f*3.14159f)*.05f:0;
 slideZ=wpn==1?(mag<=0?.035f:kick*.045f):0;pumpZ=pumpT>0?sinf(pumpT/.5f*3.14159f)*.09f:0;gunModel(wpn);
 float lx=0,ly=-magY,lz=-magY*.5f;magY=slideZ=0;if(wpn==3){lz=-pumpZ;if(t>0){ly=-fabsf(sinf(t*18))*.09f;lz=-.16f;}}if(chZ>0){lx=-.03f;ly=.07f;lz=-.3f-chZ;}pumpZ=chZ=0;DWORD sl=0x222c3a,gl=0x8a7350;
 if(!wpn||wpn==3){hand(0,-.082f,-.078f,-1,gl);limb(-.01f,-.1f,-.11f,-.13f,-.23f,-.32f,.036f,sl);hand(.012f+lx,-.045f+ly,.19f+lz,1,gl);limb(.03f+lx,-.06f+ly,.17f+lz,.21f,-.22f,-.08f,.036f,sl);}
 else{hand(-.012f,-.068f,-.048f,-1,gl);hand(.014f,-.075f,-.04f,1,gl);limb(-.02f,-.09f,-.08f,-.12f,-.22f,-.3f,.036f,sl);limb(.03f,-.09f,-.07f,.2f,-.22f,-.22f,.036f,sl);}
 if(torch&&wpn==0){mat(6);ball(.032f,.02f,.3f,.013f,0xfff2cc);}
 if(muzzle>0&&wpn!=2){mat(6);ball(0,.015f,wpn==1?.15f:.53f,.052f,0xff9030);ball(0,.015f,wpn==1?.15f:.53f,.03f,0xffd070);ball(0,.015f,wpn==1?.18f:.57f,.018f,0xfff4c0);}}
void ortho(){if(prog)useP(0);gLastMat=-99;gLastCol=0xFFFFFFFF;glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,H,0,-1,1);glMatrixMode(GL_MODELVIEW);glLoadIdentity();}
void rectBegin(){gBatch=true;glBegin(GL_QUADS);}
void rectEnd(){glEnd();gBatch=false;}
void rect(int x,int y,int w,int h,DWORD c){col(c);if(!gBatch)glBegin(GL_QUADS);glVertex2i(x,y);glVertex2i(x+w,y);glVertex2i(x+w,y+h);glVertex2i(x,y+h);if(!gBatch)glEnd();}
void drawStatic(){ // everything that does not move: compiled into display lists, one per material
 mat(wh?8:1);box(10,-.05f,10,20,.1f,20,wh?0x77776f:0x9a6a42);
 {struct R{float x,y,w,h;int m;DWORD c;};static const R rm[]={{1,1,4,3,4,0x3c5a6a},{12,1,7,3,8,0xd8d0c0},{1,9,6,3,4,0x4a5a40},{11,13,8,3,8,0x808488},{1,13,6,3,4,0x6a3a40},{1,6,18,2,8,0xb8a890}};for(auto&r:rm)if(!wh){mat(r.m);box(r.x+r.w/2,.001f,r.y+r.h/2,r.w,.004f,r.h,r.c);}}
 mat(5);box(10,1.45f,10,20,.1f,20,0xc9c6bd);
 mat(3);for(int i=4;i<M;i+=4)box(10,1.365f,(float)i,20,.07f,.16f,0x4a3626); // ceiling beams
 for(int y=0;y<M;y++)for(int x=0;x<M;x++){if(mp[y][x]=='#'){mat(2);static const DWORD wc[]={0xc2b59a,0x9fb0b4,0xb8a0a0,0xa8b098,0xd0c4a0,0xaaa4b8};box(x+.5f,.7f,y+.5f,1,1.4f,1,wc[(x/7+y/4*3)%6]);}
  if(mp[y][x]=='D'){bool ew=solid(x-1,y)&&solid(x+1,y);float sx=ew?1:.1f,sz=ew?.1f:1;mat(3);box(x+.5f,.57f,y+.5f,sx,1.14f,sz,0x7a4d2b);
   box(x+.5f,.8f,y+.5f,ew?.7f:.13f,.45f,ew?.13f:.7f,0x6a4022);box(x+.5f,.3f,y+.5f,ew?.7f:.13f,.35f,ew?.13f:.7f,0x6a4022);
   mat(0);ball(x+(ew?.85f:.5f),.55f,y+(ew?.5f:.85f),.07f,0xd8b450);mat(2);box(x+.5f,1.27f,y+.5f,ew?1:.3f,.26f,ew?.3f:1,0xc2b59a);}}
 for(float x=2;x<M;x+=4)for(float y=2;y<M;y+=4){if(solid(x,y))continue;mat(0);box(x,1.39f,y,.5f,.03f,.2f,0x555555);mat(6);box(x,1.37f,y,.44f,.02f,.15f,0xfff3d0);}
 furniture();
 for(auto&p:props)prop(p); // v12: props were defined in v11 but never drawn
}
void buildStatic(){for(int m=0;m<9;m++){gBuildMat=m;glNewList(staticList[m],GL_COMPILE);drawStatic();glEndList();}
 gBuildMat=-1;gCurMat=0;staticDirty=false;gLastCol=0xFFFFFFFF;}
void render(int ww,int wh2){
 glViewport(0,0,ww,wh2);glClearColor(.01f,.012f,.02f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 glEnable(GL_DEPTH_TEST);glEnable(GL_CULL_FACE);glCullFace(GL_BACK); // shader normalises, so no GL_NORMALIZE needed
 float eh=eyeH();glMatrixMode(GL_PROJECTION);glLoadIdentity();gluPerspective(set.fov-ads*26,(double)ww/wh2,.03,60);
 float cx=px-sinf(pa)*lean*.3f,cz=py+cosf(pa)*lean*.3f;if(blocked(cx,cz)){cx=px;cz=py;}
 gluLookAt(cx,eh,cz,cx+cosf(pa)*cosf(pitch),eh+sinf(pitch),cz+sinf(pa)*cosf(pitch),-sinf(pa)*lean*.18f,1,cosf(pa)*lean*.18f);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 if(prog){useP(prog);gLastMat=-99;u3(uE,cx,eh,cz);
  u1(uF,muzzle>0?1.f:torch?.3f:0.f);u1(uQ,(float)set.light);u1(uT,GetTickCount()*.001f);
  u1(uB,set.bright*.01f);u1(uFog,set.light==0?6.f:8.f);
  // one dynamic light: explosion > your muzzle > enemy muzzle > flashlight
  float lpx=cx,lpy=eh,lpz=cz,lcr=0,lcg=0,lcb=0,spot=0;
  if(torch){lcr=1.5f;lcg=1.42f;lcb=1.25f;spot=.8f;}
  for(auto&e:a)if(e.flash>0){lpx=e.x;lpy=.72f;lpz=e.y;lcr=1.6f;lcg=1.05f;lcb=.45f;spot=0;break;}
  if(muzzle>0){lpx=cx;lpy=eh;lpz=cz;lcr=1.8f;lcg=1.15f;lcb=.5f;spot=0;}
  for(auto&f:fx)if(f.k==3&&f.t>.22f){lpx=f.x;lpy=f.z;lpz=f.y;lcr=2.6f;lcg=1.2f;lcb=.4f;spot=0;break;}
  u3(uLP,lpx,lpy,lpz);u3(uLC,lcr,lcg,lcb);u3(uLD,cosf(pa)*cosf(pitch),sinf(pitch),sinf(pa)*cosf(pitch));u1(uLS,spot);}
 {static int lastSum=-1;int sum=wh*100000;for(int y=0;y<M;y++)for(int x=0;x<M;x++)if(mp[y][x]=='D')sum+=y*M+x+1;
  if(sum!=lastSum){lastSum=sum;staticDirty=true;}} // a door opened/closed: rebuild static lists
 if(staticDirty)buildStatic();
 for(int m=0;m<9;m++){mat(m);glCallList(staticList[m]);}
 gLastCol=0xFFFFFFFF;
 float fwdx=cosf(pa),fwdz=sinf(pa);
 if(set.light>0){ // fake volumetric cones under ceiling lights
  glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthMask(GL_FALSE);mat(6);
  glColor4f(1,.9f,.7f,set.light==2?.045f:.028f);gLastCol=0xFFFFFFFF;
  for(float x=2;x<M;x+=4)for(float y=2;y<M;y+=4){if(solid(x,y))continue;
   float dx=x-px,dy=y-py;if(dx*dx+dy*dy>169||dx*fwdx+dy*fwdz<-2)continue;
   glPushMatrix();glTranslatef(x,.16f,y);glRotatef(-90,1,0,0);glScalef(.95f,.95f,1.2f);glCallList(coneList);glPopMatrix();}
  glDepthMask(GL_TRUE);glDisable(GL_BLEND);}
 {static DWORD op[M][M];for(int y=0;y<M;y++)for(int x=0;x<M;x++)if(LEVEL[y][x]=='D'){if(mp[y][x]=='D'){op[y][x]=0;continue;}if(!op[y][x])op[y][x]=GetTickCount();float g=min(95.f,(GetTickCount()-op[y][x])*.3f);bool ew=solid(x-1,y)&&solid(x+1,y);
   glPushMatrix();glTranslatef(x+(ew?0:.5f),0,y+(ew?.5f:0));glRotatef(ew?-g:g,0,1,0);mat(3);box(ew?.5f:0,.57f,ew?0:.5f,ew?.98f:.06f,1.14f,ew?.06f:.98f,0x7a4d2b);mat(0);ball(ew?.86f:.06f,.55f,ew?.06f:.86f,.04f,0xd8b450);glPopMatrix();}}
 if(set.shadow>0){ // soft contact shadows
  glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);mat(0);
  for(auto&f:FU){if(f.w<=0)continue;float ccx=f.x+f.w/2,ccz=f.z+f.d/2,dx=ccx-px,dy=ccz-py;
   if(dx*dx+dy*dy>100||dx*fwdx+dy*fwdz<-2)continue;
   if(set.shadow==2)blobShadow(ccx,ccz,f.w+.34f,f.d+.34f,.13f);
   blobShadow(ccx,ccz,f.w+.18f,f.d+.18f,set.shadow==2?.2f:.3f);}
  for(auto&e:a){float dx=e.x-px,dy=e.y-py;if(dx*dx+dy*dy>100||dx*fwdx+dy*fwdz<-1.5f)continue;
   if(set.shadow==2)blobShadow(e.x,e.y,.52f,.52f,.14f);
   blobShadow(e.x,e.y,.36f,.36f,set.shadow==2?.24f:.32f);}
  glDepthMask(GL_TRUE);glDisable(GL_BLEND);gLastCol=0xFFFFFFFF;}
 for(auto&e:a){float dx=e.x-px,dy=e.y-py;if(dx*fwdx+dy*fwdz<-1.2f)continue;human(e);} // frustum cull
 for(size_t i=0;i<fx.size();i++){auto&f=fx[i];if(set.particles==0&&(i&1)&&f.k==0)continue;
  mat(f.k?6:0);box(f.x,f.z-(f.k==1?(.35f-f.t)*.5f:f.k==2?(.4f-f.t)*(.4f-f.t)*4:0),f.y,.02f,.02f,.02f,f.k==3?0xffa030:f.k==2?0xd0a030:f.k?0x991111:0x0a0a0a);}
 if(!sm.empty()){static GLubyte st[128];static bool stInit=false;
  if(!stInit){stInit=true;for(int i=0;i<128;i++)st[i]=(i/4)%2?0x55:0xaa;}
  glEnable(GL_POLYGON_STIPPLE);glPolygonStipple(st);mat(6);
  int n=set.particles==0?12:set.particles==1?22:34;
  for(auto&m:sm){float dx=m.x-px,dy=m.y-py;if(dx*fwdx+dy*fwdz<-2)continue;
   for(int i=0;i<n;i++){float r=.8f*(i%5)/4;ballLow(m.x+sinf(i*2.4f)*r,.15f+(i%7)*.17f,m.y+cosf(i*2.4f)*r,.28f,i%2?0x9a9a9a:0x848484);}}
  glDisable(GL_POLYGON_STIPPLE);}
 for(auto&d:drops){float dx=d.x-px,dy=d.y-py;if(dx*fwdx+dy*fwdz<-1)continue;mat(7);for(int i=0;i<6;i++)box(d.x+sinf(i*2.1f)*.11f,.012f,d.y+cosf(i*1.7f)*.11f,.05f,.016f,.016f,0xe0b040);
  glPushMatrix();glTranslatef(d.x+.12f,.025f,d.y+.1f);glRotatef(d.x*97,0,1,0);glRotatef(90,0,0,1);glScalef(.7f,.7f,.7f);gunModel(d.w);glPopMatrix();}
 viewmodel(ww,wh2);
}

void text(HDC,int x,int y,const char*s,COLORREF c=RGB(230,230,230)){gLastCol=0xFFFFFFFF;glColor3ub(GetRValue(c),GetGValue(c),GetBValue(c));glRasterPos2i(x,y+12);glListBase(font);glCallLists(strlen(s),GL_UNSIGNED_BYTE,s);}

void edgeFx(float r,float g,float b,float a,int d){ // vignette / hurt gradient, ortho space
 if(a<=0)return;glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glBegin(GL_QUADS);
 auto v=[&](int x,int y,float al){glColor4f(r,g,b,al);glVertex2i(x,y);};
 v(0,0,a);v(d,0,0);v(d,H,0);v(0,H,a);
 v(W,0,a);v(W-d,0,0);v(W-d,H,0);v(W,H,a);
 v(0,0,a);v(W,0,a);v(W,d,0);v(0,d,0);
 v(0,H,a);v(W,H,a);v(W,H-d,0);v(0,H-d,0);
 glEnd();glDisable(GL_BLEND);gLastCol=0xFFFFFFFF;}
void drawSettings(HDC d){
 rect(105,14,430,332,0x0b1016);rect(105,14,430,3,0x2a7aa8);rect(105,343,430,3,0x2a7aa8);
 text(d,140,26,prevState==1?"PAUSED  -  SETTINGS":"SETTINGS",RGB(140,220,255));
 static const char* lab[14]={"Preset","Lighting","Shadows","Model Detail","Particles","Post FX (vignette)","MSAA","VSync","FPS Cap","Fullscreen","FOV","Brightness","Mouse Sensitivity","Show FPS"};
 static const char* pre[5]={"Low","Medium","High","Ultra","Custom"};
 static const char* li[3]={"Simple","Normal","Enhanced"};
 static const char* sh[3]={"Off","Blob","Soft"};
 static const char* de[3]={"Low","Medium","High"};
 static const char* on[2]={"Off","On"};
 static const char* cap[4]={"Unlimited","60","120","240"};
 char val[14][48];
 snprintf(val[0],48,"%s",pre[set.preset]);snprintf(val[1],48,"%s",li[set.light]);
 snprintf(val[2],48,"%s",sh[set.shadow]);snprintf(val[3],48,"%s",de[set.detail]);
 snprintf(val[4],48,"%s",de[set.particles]);snprintf(val[5],48,"%s",on[set.post]);
 if(set.msaa)snprintf(val[6],48,"%dx (restart)",set.msaa);else snprintf(val[6],48,"Off");
 snprintf(val[7],48,"%s",on[set.vsync]);snprintf(val[8],48,"%s",cap[set.fpscap]);
 snprintf(val[9],48,"%s",on[set.fs]);snprintf(val[10],48,"%d",set.fov);
 snprintf(val[11],48,"%d%%",set.bright);snprintf(val[12],48,"%d%%",set.sens);
 snprintf(val[13],48,"%s",on[set.showfps]);
 for(int i=0;i<14;i++){int y=58+i*17;
  if(i==setSel)rect(128,y-2,384,16,0x1d3a4a);
  text(d,140,y,lab[i],i==setSel?RGB(255,255,255):RGB(170,180,190));
  text(d,380,y,val[i],i==setSel?RGB(140,255,180):RGB(200,210,220));}
 text(d,140,302,"UP/DOWN select    LEFT/RIGHT change",RGB(150,160,170));
 text(d,140,320,"ESC back    Q quit    (saved automatically)",RGB(150,160,170));}
void hud(HDC d){
 char b[160];
 if(state==4){drawSettings(d);return;}
 if(state==1){
  if(set.post)edgeFx(0,0,0,.34f,110);
  if(hurt>0)edgeFx(.7f,0,0,min(.55f,hurt*.55f),90);
  if(health<35&&health>0)edgeFx(.6f,0,0,.18f+.12f*sinf(GetTickCount()*.006f),100);
  rect(528,28,104,104,0x0b1016);rectBegin();
  for(int y=0;y<M;y++)for(int x=0;x<M;x++)if(mp[y][x]!='.'&&mp[y][x]!=' ')rect(530+x*5,30+y*5,5,5,mp[y][x]=='D'?0xb07030:0x667077);
  rectEnd();
  int left=0,cf=0;for(auto&e:a){if(e.type==SUS&&e.st==IDLE)left++;if(e.st==SURR)cf++;if(e.st!=DEAD&&(e.type==OFF||(dist(px,py,e.x,e.y)<14&&los(px,py,e.x,e.y))))rect(529+e.x*5,29+e.y*5,3,3,e.type==OFF?0x3399ff:e.type==CIV?0xffffff:0xff3333);
   if(e.st==SURR&&dist(px,py,e.x,e.y)<1.6f)text(d,270,210,"[E] CUFF");}
  rect(529+px*5,29+py*5,3,3,0x22ff66);rect(529+(int)((px+cosf(pa)*.8f)*5),29+(int)((py+sinf(pa)*.8f)*5),3,3,0xaaffcc);
  char o[120];snprintf(o,120,"SUSPECTS AT LARGE: %d   TO CUFF: %d   %s  TASER: %d",left,cf,wpn==0?(semi?"RIFLE SEMI":"RIFLE AUTO"):wpn==1?"PISTOL":wpn==3?"SHOTGUN":"TASER",taser);text(d,10,30,o,RGB(120,220,255));
  snprintf(o,120,"H frag %d   J smoke %d   Y restrain",frags,smokes);text(d,10,46,o,RGB(170,170,170));
  if(marker>0)for(int i=4;i<10;i++){rect(320-i,180-i,2,2,0xffffff);rect(320+i,180-i,2,2,0xffffff);rect(320-i,180+i,2,2,0xffffff);rect(320+i,180+i,2,2,0xffffff);}
  if(wpn!=2&&mag<=(wpn?3:6))text(d,270,235,reloadT>0?"RELOADING":mag?"LOW AMMO - R":"EMPTY - PRESS R",RGB(255,120,80));
  {int g=4+(int)(moving*7)+(ads>.5f?-2:0)+(spr>.5f?6:0);if(g<2)g=2; // dynamic crosshair
   rect(W/2-g-7,H/2-1,7,2,0x99ffaa);rect(W/2+g,H/2-1,7,2,0x99ffaa);
   rect(W/2-1,H/2-g-7,2,7,0x99ffaa);rect(W/2-1,H/2+g,2,7,0x99ffaa);rect(W/2-1,H/2-1,2,2,0xccffdd);}if(t_flashfx>0){glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glColor4f(1,1,1,min(1.f,t_flashfx));glRecti(0,0,W,H);glDisable(GL_BLEND);gLastCol=0xFFFFFFFF;}rect(10,H-38,162,7,0x222222);rect(11,H-37,(int)(max(0.f,min(100.f,health))*1.6f),5,health>50?0x33cc66:health>25?0xddaa22:0xdd3322);
  snprintf(b,160,"HP %d   AMMO %d / %d mags   FLASH %d   TEAM: %s",(int)max(0.f,health),mag,mags,flashes,hold?"HOLD":"FOLLOW");text(d,10,H-20,b);
  text(d,10,8,"F yell E use B breach Z move V hold C melee L light TAB settings",RGB(170,170,170));
  if(set.showfps){snprintf(b,160,"%d FPS",(int)(fpsVal+.5f));text(d,565,8,b,RGB(140,255,160));}
  if(msgT>0)text(d,150,H-60,msg,RGB(255,220,90));return;}
 rect(60,40,520,280,0x0b1016);
 if(state==0){const char*L[]={"BREACH: ZERO HOUR  -  VERSION 12","Warrant service: armed suspects and civilians inside.","Yell first. Shoot only when a weapon is aimed or after a warning.",
  "WASD move   MOUSE look   SHIFT run   CTRL crouch","LEFT CLICK fire   RIGHT CLICK aim   F yell   E cuff/door","G flash R reload V hold B breach Q/X lean L light 1-4 guns",wh?"ENTER deploy    M: WAREHOUSE    TAB: settings":"ENTER deploy    M: HOUSE    TAB: settings"};
  for(int i=0;i<7;i++)text(d,100,65+i*34,L[i]);return;}
 int ar=0,kd=0,civ=0;for(auto&e:a){if(e.type==SUS&&e.st==CUFF)ar++;if(e.type==SUS&&e.st==DEAD)kd++;if(e.type==CIV&&e.st==DEAD)civ++;}
 int sc=max(0,min(100,(state==3?50:0)+ar*7+(civ?0:10)-penalty));
 text(d,100,70,state==3?"MISSION COMPLETE":"MISSION FAILED - YOU WERE HIT");
 snprintf(b,160,"Suspects arrested: %d    killed: %d",ar,kd);text(d,100,120,b);
 snprintf(b,160,"Civilians killed: %d    ROE penalty: -%d",civ,penalty);text(d,100,150,b);
 snprintf(b,160,"Time: %d s    SCORE: %d / 100    GRADE: %c",(int)missionT,sc,sc>=90?'S':sc>=75?'A':sc>=60?'B':sc>=40?'C':'F');text(d,100,180,b);
 text(d,100,260,"ENTER = new mission    ESC = quit");
}

HWND g_hwnd=0;bool fsOn=false;RECT winRect; LONG winStyle=0;
void toggleFullscreen(HWND h,bool on){if(on==fsOn)return;fsOn=on;
 if(on){GetWindowRect(h,&winRect);winStyle=GetWindowLongA(h,GWL_STYLE);
  HMONITOR mon=MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST);MONITORINFO mi;mi.cbSize=sizeof(mi);GetMonitorInfoA(mon,&mi);
  SetWindowLongA(h,GWL_STYLE,WS_POPUP|WS_VISIBLE);
  SetWindowPos(h,HWND_TOP,mi.rcMonitor.left,mi.rcMonitor.top,mi.rcMonitor.right-mi.rcMonitor.left,mi.rcMonitor.bottom-mi.rcMonitor.top,SWP_FRAMECHANGED);}
 else{SetWindowLongA(h,GWL_STYLE,winStyle);
  SetWindowPos(h,0,winRect.left,winRect.top,winRect.right-winRect.left,winRect.bottom-winRect.top,SWP_FRAMECHANGED|SWP_NOZORDER);}}
void changeSetting(int dir){
 auto cyc=[](int&v,int n,int d){v=(v+d+n)%n;};
 switch(setSel){
  case 0:set.preset=set.preset>=4?(dir>0?0:3):(set.preset+dir+4)%4;applyPreset();break;
  case 1:cyc(set.light,3,dir);set.preset=4;break;
  case 2:cyc(set.shadow,3,dir);set.preset=4;break;
  case 3:cyc(set.detail,3,dir);set.preset=4;staticDirty=true;break;
  case 4:cyc(set.particles,3,dir);set.preset=4;break;
  case 5:set.post=!set.post;set.preset=4;break;
  case 6:{int v=set.msaa==0?0:set.msaa==2?1:set.msaa==4?2:3;v=(v+dir+4)%4;set.msaa=v==0?0:v==1?2:v==2?4:8;set.preset=4;break;}
  case 7:set.vsync=!set.vsync;applyVSync();break;
  case 8:cyc(set.fpscap,4,dir);break;
  case 9:set.fs=!set.fs;if(g_hwnd)toggleFullscreen(g_hwnd,set.fs!=0);break;
  case 10:set.fov=max(60,min(90,set.fov+dir*2));break;
  case 11:set.bright=max(70,min(130,set.bright+dir*5));break;
  case 12:set.sens=max(40,min(220,set.sens+dir*10));break;
  case 13:set.showfps=!set.showfps;break;}
 saveSettings();}
void openSettings(){if(state!=4){prevState=state;state=4;}}
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_DESTROY){if(h==g_hwnd)PostQuitMessage(0);return 0;} // dummy MSAA window must not quit the game
 if(m==WM_KEYDOWN&&(!(l&(1<<30))||state==4)){bool rep=(l&(1<<30))!=0;
  if(w==VK_F11&&!rep){set.fs=!set.fs;toggleFullscreen(h,set.fs!=0);saveSettings();}
  else if(state==4){
   if(!rep&&(w==VK_ESCAPE||w==VK_TAB||w=='P'||w==VK_RETURN))state=prevState;
   else if(!rep&&w=='Q')DestroyWindow(h);
   else if(w==VK_UP||w=='W')setSel=(setSel+13)%14;
   else if(w==VK_DOWN||w=='S')setSel=(setSel+1)%14;
   else if(w==VK_LEFT||w=='A')changeSetting(-1);
   else if(w==VK_RIGHT||w=='D'||w==VK_SPACE)changeSetting(1);}
  else if(w==VK_TAB||w=='P')openSettings();
  else if(w==VK_ESCAPE){if(state==1)openSettings();else DestroyWindow(h);}
  else if(state!=1){if(w=='M'){wh=!wh;reset();}if(w==VK_RETURN){reset();pitch=0;state=1;say("T O C to entry team. You are clear to breach.",4);}}
  else if(w=='L'){torch=!torch;bang(.05f,.3f);}else if(w=='F')yell();else if(w=='E')use();else if(w=='G')flashbang();
  else if(w>='1'&&w<='4'){int n=w-'1';if(n!=wpn){ammo[wpn]=mag;wpn=n;mag=ammo[n];reloadT=0;draw=.4f;say("Changing weapon.",0,true);}}
  else if(w=='T')semi=!semi;
  else if(w=='C')melee();
  else if(w=='I'&&reloadT<=0)insT=2;
  else if(w=='H')toss(0);
  else if(w=='J')toss(1);
  else if(w=='Y'){restrain=12;bm=0;say("Cuff them up.",0,true);say("Restraining now.");}
  else if(w=='Z'){float r=.3f;while(r<8&&!solid(px+cosf(pa)*(r+.3f),py+sinf(pa)*(r+.3f)))r+=.2f;bX=px+cosf(pa)*r;bY=py+sinf(pa)*r;bdx=bdy=0;bm=3;say("Moving to your point.");}
  else if(w=='B')breach();
  else if(w=='R'&&wpn!=2&&mags>0&&reloadT<=0&&mag<(wpn==3?8:wpn?15:30)){mags--;reloadT=1.6f;say("Reloading, cover me!",-2,true);}
  else if(w=='V'){bm=0;hold=!hold;say(hold?"Team, hold position.":"Team, on me.",-2,true);}
  return 0;}
 return DefWindowProcA(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE in,HINSTANCE,LPSTR,int show){
 SetProcessDPIAware();CoInitialize(0);srand(GetTickCount());loadSettings();
 CoCreateInstance(C_V,0,CLSCTX_ALL,I_V,(void**)&vMe);CoCreateInstance(C_V,0,CLSCTX_ALL,I_V,(void**)&vNpc);
 WNDCLASSA c={0};c.style=CS_OWNDC;c.lpfnWndProc=proc;c.hInstance=in;c.lpszClassName="breach";c.hCursor=LoadCursor(0,IDC_ARROW);RegisterClassA(&c);
 HWND hw=CreateWindowA("breach","BREACH: Zero Hour",WS_OVERLAPPEDWINDOW|WS_VISIBLE|WS_MAXIMIZE,0,0,1280,720,0,0,in,0);
 HDC dc=GetDC(hw);int pfIdx=0;
 if(set.msaa){ // query ARB multisample formats on a hidden dummy window, then recreate with MSAA
  HWND dh=CreateWindowA("breach","",WS_POPUP,0,0,1,1,0,0,in,0);HDC ddc=GetDC(dh);
  PIXELFORMATDESCRIPTOR pf={sizeof(pf),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};pf.cDepthBits=24;
  SetPixelFormat(ddc,ChoosePixelFormat(ddc,&pf),&pf);
  HGLRC tmp=wglCreateContext(ddc);wglMakeCurrent(ddc,tmp);
  typedef BOOL(APIENTRY*CHOOSE)(HDC,const int*,const FLOAT*,UINT,int*,UINT*);
  CHOOSE choose=(CHOOSE)wglGetProcAddress("wglChoosePixelFormatARB");
  if(choose){int at[]={0x2001,1,0x2010,1,0x2011,1,0x2013,0x202B,0x2014,32,0x2022,24,0x2041,1,0x2042,set.msaa,0};
   UINT n=0;if(!choose(ddc,at,0,1,&pfIdx,&n)||!n)pfIdx=0;}
  wglMakeCurrent(0,0);wglDeleteContext(tmp);ReleaseDC(dh,ddc);DestroyWindow(dh);
  bool ok=false;
  if(pfIdx){PIXELFORMATDESCRIPTOR pf2;memset(&pf2,0,sizeof(pf2));pf2.nSize=sizeof(pf2);
   DescribePixelFormat(dc,pfIdx,sizeof(pf2),&pf2);ok=SetPixelFormat(dc,pfIdx,&pf2)!=0;}
  if(pfIdx&&!ok){ReleaseDC(hw,dc);DestroyWindow(hw);
   hw=CreateWindowA("breach","BREACH: Zero Hour",WS_OVERLAPPEDWINDOW|WS_VISIBLE|WS_MAXIMIZE,0,0,1280,720,0,0,in,0);
   dc=GetDC(hw);pfIdx=0;}}
 if(!pfIdx){PIXELFORMATDESCRIPTOR pf={sizeof(pf),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};pf.cDepthBits=24;
  SetPixelFormat(dc,ChoosePixelFormat(dc,&pf),&pf);}
 wglMakeCurrent(dc,wglCreateContext(dc));initGL(dc);
 g_hwnd=hw;if(set.fs)toggleFullscreen(hw,true);
 openAudio();reset();
 LARGE_INTEGER freq,lastQ,frameQ;QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&lastQ);
 MSG m;bool grab=false;
 while(1){QueryPerformanceCounter(&frameQ);
  while(PeekMessageA(&m,0,0,0,PM_REMOVE)){if(m.message==WM_QUIT)return 0;TranslateMessage(&m);DispatchMessageA(&m);}
  LARGE_INTEGER nowQ;QueryPerformanceCounter(&nowQ);
  float raw=(float)((double)(nowQ.QuadPart-lastQ.QuadPart)/(double)freq.QuadPart);lastQ=nowQ;
  if(raw>0)fpsVal=fpsVal?fpsVal*.95f+(1.f/raw)*.05f:1.f/raw;
  float dt=min(.05f,max(.0005f,raw));
  RECT cr;GetClientRect(hw,&cr);if(cr.bottom<1){Sleep(30);continue;}
  bool want=state==1&&GetForegroundWindow()==hw;POINT mid={cr.right/2,cr.bottom/2};ClientToScreen(hw,&mid);
  if(want){POINT q;GetCursorPos(&q);
   if(grab){pa+=(q.x-mid.x)*(.0024f-ads*.0012f)*set.sens*.01f;pitch=max(-1.2f,min(1.2f,pitch-(q.y-mid.y)*.0022f*set.sens*.01f));}
   SetCursorPos(mid.x,mid.y);}
  if(want!=grab){ShowCursor(!want);grab=want;}
  if(want)update(dt);
  pump();render(cr.right,cr.bottom);ortho();hud(dc);SwapBuffers(dc);
  int cap=set.fpscap==1?60:set.fpscap==2?120:set.fpscap==3?240:0;
  if(cap){double target=1.0/cap;for(;;){LARGE_INTEGER tt;QueryPerformanceCounter(&tt);
   double el=(double)(tt.QuadPart-frameQ.QuadPart)/(double)freq.QuadPart;if(el>=target)break;
   if(target-el>.002)Sleep(1);else Sleep(0);}}
  else Sleep(1);}
}
