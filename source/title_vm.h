#pragma once
// Compile title tracks once. Keep the form VM free for subsequent selections.
typedef struct {
 char file[48],name[48];
 int normal,hover,start,fade,from,to,x,y,dx,dy,move,action;
} MenuTrack;
static struct {
 MenuTrack button[2][6],back,flake[24];
 int cached,count[2],snow,ready,group,end[2],intro,fade,skip,frame;
 U epoch;
} menuVM;

static int menuAction(const char *label){
 const char *known[]={"GO_STORY","GO_LOAD","CONFIG","OMAKE","CHECK_QUIT",
                      "GO_EX_CG","GO_EX_SCENE","GO_EX_MUSIC","","GO_EX_AFTER","RET_EX"};
 for(int i=0;i<11;i++)if(*known[i]&&!strcasecmp(known[i],label))return i;
 return -1;
}
static int menuSprite(MenuTrack *t,int frame){
 Sprite *s=sprite(t->file,frame);return s&&s->t.data;
}
static int menuObject(MenuTrack *t,const char *name,int button){
 for(int i=0;i<fes.count;i++){
  char key[48];int id,hot,unused,off,pri;
  if(sscanf(fes.line[i],"%47s",key)!=1||strcmp(key,name))continue;
  if(button){
   if(sscanf(fes.line[i],"%*s %47s %d %d %d %d %d",t->file,&id,&hot,&unused,&off,&pri)!=6)continue;
   t->hover=hot;
  }else if(sscanf(fes.line[i],"%*s %47s %d pl[%d]",t->file,&id,&pri)!=3)continue;
  strcpy(t->name,name);t->normal=id;return 1;
 }
 return 0;
}
static int menuGroup(int g){
 int start=fLabel(g?"SETBTN_EX":"SETBTN_NORMAL"),wait=fLabel(g?"WAIT_EX":"WAIT_NORMAL");
 if(start<0||wait<0)return 0;
 int clock=0;
 for(int i=start;i<fes.count&&*fes.line[i]!='#';i++){
  char name[48];int duration,a,b;
  if(sscanf(fes.line[i],"wait %d",&duration)==1){
   if(duration<0||duration>600)return 0;
   clock+=duration;continue;
  }
  if(sscanf(fes.line[i],"%47s fade %d %d %d",name,&duration,&a,&b)!=4)continue;
  if(menuVM.count[g]>=6||duration<1||duration>600||(unsigned)a>255||(unsigned)b>255)return 0;
  MenuTrack *t=menuVM.button[g]+menuVM.count[g]++;
  if(!menuObject(t,name,1))return 0;
  t->start=clock;t->fade=duration;t->from=a;t->to=b;t->action=-1;
  char match[80];snprintf(match,sizeof match,"(_CLICK_L_==%s)",name);
  for(int j=wait;j+1<fes.count&&*fes.line[j]!='#';j++)if(strstr(fes.line[j],match)){
   char target[48];
   if(sscanf(fes.line[j+1],"next %47s",target)==1)t->action=menuAction(target);
   else if(!strncmp(fes.line[j+1],"opensite ",9))t->action=8;
   break;
  }
  if(t->action<g*5||t->action>=5+g*6)return 0;
  for(int j=0;j<menuVM.count[g]-1;j++)if(menuVM.button[g][j].action==t->action)return 0;
  for(int j=start;j<i;j++){
   char obj[48];int x,y,d;
   if(sscanf(fes.line[j],"%47s pos @%d %d",obj,&x,&y)==3&&!strcmp(obj,name)){t->x=x;t->y=y;}
   if(sscanf(fes.line[j],"%47s move %d @%d %d",obj,&d,&x,&y)==4&&!strcmp(obj,name)){
    if(d<1||d>600)return 0;
    t->dx=x;t->dy=y;t->move=d;
   }
  }
  int end=clock+(t->move>duration?t->move:duration);
  if(end>menuVM.end[g])menuVM.end[g]=end;
 }
 return menuVM.count[g]==5+g;
}
static int menuCompile(void){
 int start=fLabel("IN2");
 if(start<0||!menuGroup(0)||!menuGroup(1))return 0;
 for(int i=start;i<fes.count&&*fes.line[i]!='#';i++){
  char obj[48];int n;
  if(sscanf(fes.line[i],"wait %d",&n)==1){
   if((unsigned)n>600)return 0;
   menuVM.intro+=n;
  }else if(sscanf(fes.line[i],"pl[0] fade %d",&n)==1)menuVM.fade=n;
  else if(sscanf(fes.line[i],"%47s disp %d",obj,&n)==2&&n){
   MenuTrack temp={0};if(menuObject(&temp,obj,0)){menuVM.back=temp;continue;}
   for(int j=0;j<24&&menuVM.snow<24;j++){
    char item[64];snprintf(item,sizeof item,"%.40s[%d]",obj,j);
    if(!menuObject(menuVM.flake+menuVM.snow,item,0))break;
    menuVM.snow++;
   }
  }
 }
 if(!menuVM.back.name[0]||menuVM.intro>1200||menuVM.fade<1||menuVM.fade>600)return 0;
 for(int g=0;g<2;g++)for(int i=0;i<menuVM.count[g];i++){
  MenuTrack *t=menuVM.button[g]+i;
  if(!menuSprite(t,t->normal)||!menuSprite(t,t->hover))return 0;
 }
 return menuSprite(&menuVM.back,menuVM.back.normal);
}
static void menuLoad(void){
 memset(&menuVM,0,sizeof menuVM);menuVM.group=-1;
 menuVM.ready=fSource(ROOT "title.fes")&&menuCompile();fReset();
}
static void menuLayer(MenuTrack *t,int frame,int dx,int dy,int opacity){
 if(opacity<=0)return;
 if(opacity>=255){layer(t->file,frame,dx,dy);return;}
 Sprite *s=sprite(t->file,frame);if(!s||!s->t.data)return;
 int x=s->xy[0]+dx,y=s->xy[1]+dy;
 int w=(x+s->t.w)*15/16-x*15/16,h=(y+s->t.h)*15/16-y*15/16;
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
  U c=s->t.data[(j*s->t.h/h)*s->t.w+i*s->t.w/w];
  blend(160+x*15/16+i,y*15/16+j,c,(c>>24)*opacity/255);
 }
}
static U menuLerp(U a,U b,unsigned f){
 U m=0xff00ff;
 return (((a&m)*(256-f)+(b&m)*f)>>8&m)|
        (((a>>8&m)*(256-f)+(b>>8&m)*f)&0xff00ff00);
}
static void menuCache(void){
 Sprite *sp=sprite(menuVM.back.file,menuVM.back.normal);
 if(!sp||!sp->t.data)return;
 Texture *t=&sp->t;
 if(t->w==1024&&t->h==768){
  // Sample at output pixel centers, keeping each RGBA pair in separate lanes.
  for(int y=0;y<720;y++){
   int v=(32*y+1)*256/30;
   const U *row=t->data+(v>>8)*1024;
   for(int x=0;x<960;x++){
    int u=(32*x+1)*256/30;
    const U *a=row+(u>>8);
    U top=menuLerp(a[0],a[1],u&255),bot=menuLerp(a[1024],a[1025],u&255);
    pixels[y][160+x]=menuLerp(top,bot,v&255)|0xff000000;
   }
  }
 }else menuLayer(&menuVM.back,menuVM.back.normal,0,0,255);
 for(int i=0;i<menuVM.snow;i++)menuLayer(menuVM.flake+i,menuVM.flake[i].normal,0,0,255);
 memcpy(titleBase,pixels,sizeof pixels);menuVM.cached=1;
}
static void menuFrame(int g,int selected,int highlight,int tick){
 if(!menuVM.cached){memset(pixels,0,sizeof pixels);menuCache();}
 int intro=g?0:menuVM.intro;
 int alpha=!g&&tick<menuVM.fade?tick*255/menuVM.fade:255;
 if(alpha==255)memcpy(pixels,titleBase,sizeof pixels);
 else for(int y=0;y<720;y++)for(int x=0;x<1280;x++)
  pixels[y][x]=menuLerp(0xff000000,titleBase[y][x],alpha);
 for(int i=0;i<menuVM.count[g];i++){
  MenuTrack *t=menuVM.button[g]+i;
  int dt=tick-intro-t->start;if(dt<0)continue;
  int a=dt>=t->fade?t->to:t->from+(t->to-t->from)*dt/t->fade;
  float u=t->move&&dt<t->move?(float)dt/t->move:1;
  menuLayer(t,highlight&&selected==i?t->hover:t->normal,t->x+lroundf(t->dx*u),t->y+lroundf(t->dy*u),a);
 }
}
static void drawScriptMenu(int g,int selected,int highlight){
 if(menuVM.group!=g){
  menuVM.group=g;menuVM.epoch=SDL_GetTicks();menuVM.skip=0;
 }
 int end=(g?0:menuVM.intro)+menuVM.end[g];
 U age=(SDL_GetTicks()-menuVM.epoch)*60ULL/1000;
 menuVM.frame=menuVM.skip||age>=(U)end?end:(int)age;
 menuFrame(g,selected,highlight,menuVM.frame);
}
