// Subtle idle movement for layered HG3 portraits without a native player.
// Coordinates are normalized to the rig height. Keep eyes and mouth rigid.
// Procedural sway is opt-in. A face key alone never implies body movement.
static int idleEnabled=0,idlePose;
static U idleTime;
static float idleGain;
static int canIdle(void){
 if(!idleEnabled||!compositor.enabled||animated||!live)return 0;
 int found=0;
 for(int i=0;i<5;i++){

  if(active[i]==2&&rig[i]&&*actors[i].layer[2])found=1;
 }
 return found;
}
// Damped secondary movement, driven by the actual stage displacement.
// Separate state per actor. Never carry momentum across cuts or model changes.
typedef struct {char key[128];U time;float x,y,offset,speed;} HairState;
static HairState hair[5];
static float followHead(HairState *s,const char *key,U now,float x,float y){
 U ms=now-s->time;
 float dx=x-s->x,dy=y-s->y;
 if(ms>180||fabsf(dx)>64||fabsf(dy)>64||strcmp(key,s->key)){
  s->speed=s->offset=0;snprintf(s->key,sizeof s->key,"%s",key);
 }else if(ms){
  s->offset=fminf(2.5f,fmaxf(-2.5f,s->offset+.105f*dx+.042f*dy));
  int steps=(ms+7)/8;float dt=.001f*ms/steps;
  for(int j=0;j<steps;j++){
   s->speed-=dt*(138.f*s->offset+14.f*s->speed);
   s->offset+=dt*s->speed;
  }
 }
 s->x=x;s->y=y;s->time=now;
 return s->offset;
}
static int bodyMotion(int i,Sprite *body,int cx,int dx,int dy){
 FaceRig *r=rig[i];
 if(!idlePose||!r||!*actors[i].layer[2]||!body->xy[3])return 0;
 int H=body->xy[3];float z=H*0.9375f/r->height;
 float x=cx-160+(dx-body->xy[2]/2)*0.9375f+r->pivot*z;
 float y=dy*0.9375f+r->seam*z-(H>2600?(H-2600)/4:0);
 float t=(idleTime%(4200u+157u*i))*6.2831853f/(4200+157*i)+i*1.71f;
 float gain=idleGain*fminf(z,1.4f);
 float lag=followHead(hair+i,body->t.key,idleTime,x,y);
 float args[5]={x,y,1.f/z,gain*1.65f*sinf(t),
   gain*(1.2f*sinf(t-.86f)+.35f*sinf(2*t-1.1f))+lag};
 // 16 header words + 20 layer descriptors precede five 8-word rig slots.
 memcpy(compositor.params+216+8*i,args,sizeof args);
 return 4+i;
}
