#pragma once
#include <cstring>
#ifdef __aarch64__
#include <arm_neon.h>
#endif
#ifdef __SWITCH__
#include "mesh_worker.hpp"
#endif
// Generated static four-layer atlases only. Screen-space inverse skinning:
// shoulder is the parent of neck, neck is the parent of head.
struct ShoulderRig {
 float x=0,y=0,s=0,turn=0,breath=0;
 bool enabled=false,manual=false,valid=false,procedural=false;
 float eye=0,lip=0;
 int lo=1024,hi=0;
 // Occupancy prefix sums for 8x8 texel blocks.
 int occupied[97][129]={};
 bool empty(int l,int t,int r,int b) const {
  l=std::clamp(l/8,0,128);r=std::clamp(r/8+1,0,128);
  t=std::clamp(t/8,0,96);b=std::clamp(b/8+1,0,96);
  return occupied[b][r]+occupied[t][l]==occupied[t][r]+occupied[b][l];
 }
 struct Zone{
  float cx,cy,rx,ry,omega,gain;
  bool hair;
  float offset=0,velocity=0;
 };
 Zone zones[16]{};
 int nz=0;
 float prev=-1,lastTurn=0,lastBreath=0;
 bool inertia() const {
  for(int i=0;i<nz;i++)if(std::abs(zones[i].offset)>.001f)return true;
  return false;
 }
 void step(float tick){
  float dt=(tick-prev)/60.f;
  if(prev<0||dt<0||dt>.3f){
   for(int i=0;i<nz;i++)zones[i].offset=zones[i].velocity=0;
  }else if(dt>0){
   int n=std::max(1,int(std::ceil(dt*120)));
   float h=dt/n;
   for(int i=0;i<nz;i++){
    auto &z=zones[i];
    float drive=z.hair?(turn-lastTurn)+.28f*(breath-lastBreath):
                        .38f*(turn-lastTurn)+(breath-lastBreath);
    for(int k=0;k<n;k++){
     z.offset+=drive*z.gain/n;
     z.velocity-=h*z.omega*(z.omega*z.offset+1.25f*z.velocity);
     z.offset=std::clamp(z.offset+h*z.velocity,-z.gain,z.gain);
    }
   }
  }
  prev=tick;lastTurn=turn;lastBreath=breath;
 }
 void load(const std::string& key){
  std::ifstream in(key+".rig");std::string tag;
  enabled=(in>>tag>>x>>y>>s)&&tag=="static4"&&x>0&&x<1024&&y>0&&y<768&&s>=.4f&&s<=2;
  while(enabled&&nz<16&&in>>tag){
   auto &z=zones[nz];
   if(!(in>>z.cx>>z.cy>>z.rx>>z.ry>>z.omega>>z.gain))break;
   if((tag=="hair"||tag=="cloth")&&std::abs(z.cx)<800&&std::abs(z.cy)<800&&
      z.rx>=32&&z.rx<=256&&z.ry>=32&&z.ry<=256&&z.omega>=4&&z.omega<=24&&z.gain>0&&z.gain<=6){
    z.hair=tag=="hair";nz++;
   }
  }
 }
 // Page-local rest clock. Background model warmup never sees this state.
 float rest=-1;
 float releaseGain=1;
 unsigned releaseStart=0;
 bool releasing=false;
 void updateRest(float t,unsigned now,bool smooth){
  if(t<0 && rest>=0 && smooth){
   if(!releasing){releaseStart=now;releasing=true;}
   float u=(now-releaseStart)/200.f;
   if(u<1){releaseGain=1-u*u*(3-2*u);return;}
  }
  setRest(t);
 }
 void setRest(float t){
  releasing=false;releaseGain=1;
  if(t<0&&rest>=0){
   prev=-1;turn=breath=0;
   for(int i=0;i<nz;i++)zones[i].offset=zones[i].velocity=0;
  }
  rest=t;
 }
 void animate(float tick){
  if(manual){step(tick);return;}
  if(rest>=0){
   float ramp=std::min(rest/36.f,1.f);
   ramp=ramp*ramp*(3-2*ramp)*releaseGain;
   breath=ramp*std::sin(rest*.02618f);
   turn=.115f*ramp*std::sin(rest*.013f)*std::cos(rest*.004f);
   step(rest);
   return;
  }
  if(!procedural){breath=turn=0;return;}
  breath=std::sin(tick*.02618f);
  turn=.34f*std::sin(tick*.012f)*std::sin(tick*.005f);
  step(tick);
 }
 struct Point {float u,v;};
 static float fall(float t){t=std::clamp(t,0.f,1.f);return 1-t*t*(3-2*t);}
 Point bind(float u,float v,float cs,float sn) const {
  float a=(u-x)/s,b=(v-y)/s;
  float shoulder=fall((b-85)/240)*fall((std::abs(a)-110)/185);
  float neck=fall((b-40)/100)*fall((std::abs(a)-98)/132);
  float head=fall((b-18)/84)*fall((std::abs(a)-90)/105);
  float dx=-a*.009f*breath*shoulder-2*turn*neck;
  float dy=3.2f*breath*shoulder;
  if(rest>=0){
   // Pin the shoulder silhouette. Chest expansion fades before the arms.
   float chest=fall((std::abs(a)-42)/94)*fall((b-164)/125)*fall((105-b)/74);
   dx=-a*.0045f*breath*chest-2*turn*neck;
   dy=breath*(.46f*head+.78f*chest);
  }
  for(int i=0;i<nz;i++){
   const auto &z=zones[i];
   float r=(a-z.cx)/z.rx,t=(b-z.cy)/z.ry;
   float w=1-r*r-t*t;
   if(w<=0)continue;
   // Pin the last grid interval at the crop boundary for both directions.
   float delta=z.offset*w*w*fall((v-710.f)/40.f);
   if(rest>=0&&z.hair){
    // Delayed lateral motion, restricted to the authored hair zones.
    float fade=std::min(1.f,rest/48.f);
    delta+=.22f*z.gain*fade*w*w*std::sin(rest*.02618f-.62f+z.cx*.002f)*fall((v-710.f)/40.f);
   }
   delta*=releaseGain;
   dx+=delta*(z.hair?1.f:(z.cx<0?-.45f:.45f));
   dy+=delta*(z.hair?.18f:1.f);
  }
  float px=a+dx,py=b+dy-65;
  return {s*(dx+head*((cs-1)*px+sn*py-3*turn)),s*(dy+head*((cs-1)*py-sn*px))};
 }
 void bounds(const unsigned char* src,int stride){
  for(int j=1;j<=96;j++){
   int count=0;
   for(int i=1;i<=128;i++){
    bool hit=false;
    for(int v=0;v<8&&!hit;v++){
     auto p=src+((j-1)*8+v)*stride+(i-1)*32;
     for(int u=3;u<32;u+=4)if(p[u]){hit=true;break;}
    }
    count+=hit;occupied[j][i]=count+occupied[j-1][i];
   }
  }
  // The prefix sum already bounds every covered texel. Round outwards.
  int l=0,r=128;
  while(l<128&&!occupied[96][l+1])++l;
  while(r>l&&occupied[96][r]==occupied[96][r-1])--r;
  lo=std::max(0,l*8-24);hi=std::min(1024,r*8+24);
 }
#ifdef __aarch64__
 // 16 source texels map to 15 destination centres. Keep the same 8.8
 // rounding as the mesh and leave the destination alpha byte untouched.
 static uint8x8_t filter8(uint8x8_t a,uint8x8_t b,uint8x8_t c,uint8x8_t d,uint8x8_t fx,int fy){
  auto u=vmlal_u8(vmlsl_u8(vshll_n_u8(a,8),a,fx),b,fx);
  auto v=vmlal_u8(vmlsl_u8(vshll_n_u8(c,8),c,fx),d,fx);
  auto low=vmlal_n_u16(vmull_n_u16(vget_low_u16(u),256-fy),vget_low_u16(v),fy);
  auto high=vmlal_n_u16(vmull_n_u16(vget_high_u16(u),256-fy),vget_high_u16(v),fy);
  return vmovn_u16(vcombine_u16(vrshrn_n_u32(low,16),vrshrn_n_u32(high,16)));
 }
 static bool solid15(const unsigned char *p,int stride,unsigned char *dst,int fy){
  auto a=vld4q_u8(p),b=vld4q_u8(p+stride);
  if(vmaxvq_u8(vorrq_u8(a.val[3],b.val[3]))==0)return true;
  if(vminvq_u8(vandq_u8(a.val[3],b.val[3]))!=255)return false;
  static constexpr unsigned char weights[16]={9,26,43,60,77,94,111,128,145,162,179,196,213,230,247,0};
  auto fx=vld1q_u8(weights);
  auto out=vld4q_u8(dst);
  for(int ch=0;ch<3;ch++){
   auto u=a.val[ch],v=b.val[ch],r=vextq_u8(u,u,1),s=vextq_u8(v,v,1);
   auto x=filter8(vget_low_u8(u),vget_low_u8(r),vget_low_u8(v),vget_low_u8(s),vget_low_u8(fx),fy);
   auto y=filter8(vget_high_u8(u),vget_high_u8(r),vget_high_u8(v),vget_high_u8(s),vget_high_u8(fx),fy);
   out.val[ch]=vsetq_lane_u8(vgetq_lane_u8(out.val[ch],15),vcombine_u8(x,y),15);
  }
  vst4q_u8(dst,out);return true;
 }
#endif
 static inline void samplePixel(const unsigned char *p,unsigned char *d,int stride,int X,int Y,int fx,int fy){
     if(!(fx|fy)){
      if(!p[3])return;
      for(int c=0;c<3;c++)d[c]=(p[c]*p[3]+d[c]*(255-p[3]))/255;
      return;
     }
     auto q=p+((X>>8)<1023?4:0);
     int st=(Y>>8)<767?stride:0;
     if((p[3]&q[3]&p[st+3]&q[st+3])==255){
      for(int c=0;c<3;c++){
       int upper=(256-fx)*p[c]+fx*q[c],lower=(256-fx)*p[st+c]+fx*q[st+c];
       d[c]=((256-fy)*upper+fy*lower+32768)>>16;
      }
      return;
     }
     int A=(256-fx)*(256-fy)*p[3],B=fx*(256-fy)*q[3],C=(256-fx)*fy*p[st+3],D=fx*fy*q[st+3];
     unsigned sum=A+B+C+D;if(!sum)return;
     for(int c=0;c<3;c++)d[c]=(unsigned(A)*p[c]+unsigned(B)*q[c]+unsigned(C)*p[st+c]+unsigned(D)*q[st+c]+(255u*65536-sum)*d[c])/(255u*65536);
 }
 // Interpolate premultiplied coverage at the silhouette. Skip empty spans.
 void draw(const unsigned char* src,int stride,unsigned* dest,int left,int top,bool stage=false,bool parallel=true,int rowStart=0,int rowEnd=720) const {
  const int xmin=stage?160:0,xmax=stage?1120:1280;
  constexpr int N=16;
#if defined(__aarch64__) && defined(__SWITCH__)
  if(stage&&!turn&&!breath){
   bool still=true;
   for(int z=0;z<nz;z++)if(zones[z].offset!=0)still=false;
   if(still){
    auto rows=[&](int first,int step){
     for(int j=first;j<720;j+=step){
      if(j+top<rowStart||j+top>=rowEnd)continue;
      int Y=((j*16+8)*256+7)/15-128;
      for(int i=lo/16*15;i<960&&i*16<hi*15;i+=15){
       if(left+i>=xmax||left+i+15<=xmin)continue;
       int x=i/15*16;
       if(empty(x,Y>>8,x+15,(Y>>8)+1))continue;
       auto p=src+(Y>>8)*stride+4*x;
       if(left+i>=xmin&&left+i+15<xmax&&solid15(p,stride,(unsigned char*)(dest+(j+top)*1280+left+i),Y&255))continue;
       for(int k=0;k<15;k++){
        if(left+i+k<xmin||left+i+k>=xmax)continue;
        int X=(((i+k)*16+8)*256+7)/15-128;
        samplePixel(p+4*k,(unsigned char*)(dest+(j+top)*1280+left+i+k),stride,X,Y,X&255,Y&255);
       }
      }
     }
    };
    if(parallel)meshWorker().submit(rows);else rows(0,1);
    return;
   }
  }
#endif
  Point grid[46][61];
  float cs=std::cos(turn*.055f),sn=std::sin(turn*.055f);
  for(int j=0;j<=45;j++)for(int i=0;i<=60;i++)
   grid[j][i]=bind(i*N*16.f/15,j*N*16.f/15,cs,sn);
  bool skip[45][60];
  for(int j=0;j<45;j++)for(int i=0;i<60;i++){
   auto a=grid[j][i],b=grid[j][i+1],c=grid[j+1][i],d=grid[j+1][i+1];
   int x0=i*N*16/15,y0=j*N*16/15;
   skip[j][i]=empty(x0+int(std::min({a.u,b.u,c.u,d.u}))-2,y0+int(std::min({a.v,b.v,c.v,d.v}))-2,
                    x0+int(std::max({a.u,b.u,c.u,d.u}))+21,y0+int(std::max({a.v,b.v,c.v,d.v}))+21);
  }
  auto bands=[&](int first,int step){
  for(int band=first;band<45;band+=step)
  for(int j=std::max(band*N,-top);j<(band+1)*N&&j+top<720;j++){
   int row=j/N;float f=(j%N)/16.f;
   auto vert=[&](int col){
    Point a=grid[row][col],b=grid[row+1][col];
    return Point{a.u+(b.u-a.u)*f,a.v+(b.v-a.v)*f};
   };
   for(int k=lo*15/16/N;k<60&&k*N<hi;k++){
    if(skip[row][k])continue;
    Point a=vert(k),b=vert(k+1);
    int du=std::lround((b.u-a.u)*16),dv=std::lround((b.v-a.v)*16);
    int u=std::lround(a.u*256),v=std::lround(a.v*256);
    // Map destination pixel centres to source texels in 8.8 fixed point.
    // Keep the fractional scale even when the mesh is perfectly still.
    const int sy=((j*16+8)*256+7)/15-128;
    for(int i=k*N;i<(k+1)*N;i++,u+=du,v+=dv){
     if(left+i<xmin||left+i>=xmax)continue;
     int X=((i*16+8)*256+7)/15-128+u,Y=sy+v;
     if(unsigned(X)>=1024*256||unsigned(Y)>=768*256)continue;
     auto p=src+(Y>>8)*stride+(X>>8)*4;
     auto d=(unsigned char*)(dest+(j+top)*1280+i+left);
     int fx=X&255,fy=Y&255;
     samplePixel(p,d,stride,X,Y,fx,fy);
    }
   }
  }
   };
#ifdef __SWITCH__
  if(parallel)meshWorker().submit(bands);else bands(0,1);
#else
  bands(0,1);
#endif
 }
};
