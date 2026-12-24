#include <time.h>
static int slotPage,cgPage,hot,fadeFrames,fadeAt,slide,quickExists;
static U strip[720][224];
static U previous[720][1280],frame[720][1280];
static U (*displayed)[1280]=frame;
static U thumb[114][152];
static void initNames(void){
 FILE *f=fopen(ROOT "ui-names.dat","rb");if(!f)return;
 int id;char value[96];
 while(fscanf(f,"%d %95s",&id,value)==2)if((unsigned)id<1024&&!strings[id][0])strcpy(strings[id],value);
 fclose(f);
}
static void snapshot(void){
 for(int y=0;y<114;y++)for(int x=0;x<152;x++)thumb[y][x]=pixels[y*720/114][160+x*960/152];
}
static void savePreview(const char *path){
 char name[160];snprintf(name,sizeof name,"%s.ui",path);
 FILE *f=fopen(name,"wb");if(!f)return;
 time_t now=time(NULL);struct tm *t=localtime(&now);char date[32]={0};
 if(t)strftime(date,sizeof date,"%Y/%m/%d %H:%M:%S",t);
 fwrite(date,1,sizeof date,f);fwrite(thumb,1,sizeof thumb,f);fclose(f);
}
static int slotDate(const char *date,int x,int y){
 if(slotLoaded<=0||slotSkin.dateMask!=0x3fff)return 0;
 FSkinRow *font=skinFind(&slotSkin,slotSkin.dateFont),*panel=skinFind(&slotSkin,"data");
 if(!font||!*font->file||!panel||!*panel->file)return 0;
 int px[14],py[14],digit[14];
 for(int i=0;i<14;i++){
  digit[i]=date[i+(i>=4)+(i>=6)+(i>=8)+(i>=10)+(i>=12)]-'0';
  if((unsigned)digit[i]>9)return 0;
  Sprite *pos=sprite(panel->file,slotSkin.datePos[i]);
  if(!pos||!pos->t.data)return 0;
  px[i]=pos->xy[0];py[i]=pos->xy[1];
  Sprite *num=sprite(font->file,digit[i]);if(!num||!num->t.data)return 0;
 }
 for(int i=0;i<14;i++)layer(font->file,digit[i],x+px[i],y+py[i]);
 return 1;
}
static void showPreview(const char *path,int x,int y){
 char name[160],date[32];snprintf(name,sizeof name,"%s.ui",path);
 FILE *f=fopen(name,"rb");if(!f)return;
 static U pic[114][152];
 int ok=fread(date,1,32,f)==32&&fread(pic,1,sizeof pic,f)==sizeof pic;fclose(f);
 if(!ok)return;
 Texture t={&pic[0][0],152,114,"slot"};
 paint(&t,160+(x+13)*15/16,(y+17)*15/16,143,107,0,0,152,114);
 if(slotDate(date,x,y))return;
 date[10]=date[19]=0;
 for(int j=0;j<2;j++){U text[32];decode((unsigned char*)date+j*11,text,32);draw(text,160+(x+182)*15/16,(y+90+j*33)*15/16,17,0x344882);}
}
static void snow(int id,int period,int tickNo){
 Sprite *s=sprite("title",id);if(!s||!s->t.data)return;
 int w=s->t.w,h=s->t.h,cx=160+(s->xy[0]+w/2)*15/16,cy=(s->xy[1]+h/2)*15/16;
 double angle=6.2831853*(tickNo%abs(period))/period;
 int c=lround(cos(angle)*273),b=lround(sin(angle)*273);
 for(int y=-34;y<=34;y++)for(int x=-34;x<=34;x++){
  int u=((x*c+y*b)>>8)+w/2,v=((y*c-x*b)>>8)+h/2;
  if((unsigned)u>=w||(unsigned)v>=h)continue;
  U col=s->t.data[v*w+u];if(col>>24)blend(cx+x,cy+y,col,col>>24);
 }
}
static void flakes(int t){
 static const int ids[]={10,11,12,15,16,17,18,35,36,37,38};
 static const int periods[]={120,180,-240,180,120,-120,120,-120,180,120,-240};
 for(int i=0;i<11;i++)snow(ids[i],periods[i],t);
}
static void transition(int frames,int move){
 memcpy(previous,displayed,sizeof previous);fadeFrames=frames;fadeAt=0;slide=move;
}
static U mixPixel(U p,U q,int a){
 U rb=(((p&0xff00ff)*(256-a)+(q&0xff00ff)*a)>>8)&0xff00ff;
 U g=(((p&0xff00)*(256-a)+(q&0xff00)*a)>>8)&0xff00;
 return 0xff000000|rb|g;
}
static void compose(void){
 memcpy(frame,pixels,sizeof frame);
 if(fadeAt>=fadeFrames)return;
 int t=++fadeAt;
 if(slide==6){
  // The name-entry background is shown only while leaving the title.
  for(int y=0;y<720;y++)for(int x=160;x<1120;x++){
   U bg=titleBase[y][x];
   if(t<=40)bg=mixPixel(bg,0xffffffff,(40-t)*128/40);
   frame[y][x]=t<=120?mixPixel(previous[y][x],bg,t*256/120):mixPixel(bg,pixels[y][x],(t-120)*256/16);
  }
  return;
 }
 if(slide==2){
  // FES button rows leave and enter in sequence, four ticks apart.
  for(int y=48;y<508;y++){
   int row=(y-100)/85;if(row<0)row=0;if(row>4)row=4;
   int u=t-4*row;int k=u<0?0:u<8?u:8;
   int v=u-24;int j=v<0?0:v<8?v:8;
   int offset=(j?8-j:k)*10/8;
   for(int x=906;x<1120;x++){
    U col=j?pixels[y][x-offset]:previous[y][x-offset];
    frame[y][x]=mixPixel(strip[y][x-896],col,32*(j?j:8-k));
   }
  }
  return;
 }
 int a=256*t/fadeFrames;
 int split=slide==3?30:slide==4?16:slide==5?16:0;
 if(split)a=t<=split?256*t/split:256*(t-split)/(fadeFrames-split);
 for(int y=0;y<720;y++)for(int x=slide==1?906:160;x<1120;x++){
  U p=previous[y][x],q=pixels[y][x];
  if(split){
   U mask=slide==5?0xffffffff:0xff000000;
   if(t<=split)q=mask;else p=mask;
  }
  frame[y][x]=mixPixel(p,q,a);
 }
}
static int voicePlayed;
static char systemKey[96];
static int auditioning;
static int playSystemClip(const char *key,int previewVoice){
 static Mix_Chunk *clip;
 if(!audioReady)return 0;
 int level=roleGain(key,1,previewVoice);
 if(key&&!level)key=NULL;
 Mix_Chunk *next=key?decodeSound(key):NULL;
 if(key&&!next)return 0;
 Mix_HaltChannel(2);
 if(clip)Mix_FreeChunk(clip);
 auditioning=previewVoice&&next;
 snprintf(systemKey,sizeof systemKey,"%s",key?key:"");
 clip=next;if(!clip)return 0;
 Mix_Volume(2,level);return Mix_PlayChannel(2,clip,0)==2;
}
static int playSystemKey(const char *key){return playSystemClip(key,0);}
static void systemVoice(int type){
 char key[48];snprintf(key,sizeof key,"a_system_%03d",type);
 if(playSystemKey(key))voicePlayed=type;
}
static void sampleText(const char32_t *str,int x,int y,int pt){
 U line[64]={0};
 for(int i=0;i<63&&str[i];i++)line[i]=str[i];
 if(pt==16){drawOutlined(line,x,y,pt,0xffffff,0);return;}
 FT_Set_Pixel_Sizes(face,0,pt);
 for(int i=0;line[i];i++){
  U ch[]={line[i],0};
  CachedGlyph *g=lookupGlyph(ch[0],pt);if(!g)continue;
  int advance=g->advance;
  for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++)draw(ch,x+dx,y+dy,pt,0);
  draw(ch,x,y,pt,0xffffff);
  x+=advance+2;
 }
}
static void basicSettings(void){

 static const int left[]={0,1,0,0,0,1,0,0,1,1,0,0,0,1,1};
 for(int i=0;i<15;i++){
  int id=100+200*(i/6)+2*(i%6);
  for(int j=0;j<2;j++){
   char key[24];snprintf(key,sizeof key,"btn_%s[%d]",j?"off":"on",i);
   int on=i<6?ruleOn(i):i>=12?settings.value[CFG_BOLD+i-12]:left[i];
   basicPart(key,j!=on,id+j+(j!=on?100:0));
  }
 }
 basicPart("def",0,900);basicPart("font_p",0,810);
 basicPart("emoteBtnLIP[0]",lipsOn,1100+10*lipsOn);
 basicPart("emoteBtnLIP[1]",!lipsOn,1200+10*!lipsOn);
 basicPart("emoteBtnEYE[0]",eyesOn,1120+10*eyesOn);
 basicPart("emoteBtnEYE[1]",!eyesOn,1220+10*!eyesOn);
 text32(U"X",920,548,16,0x227d17);text32(U"Y",920,602,16,0x227d17);
 for(int i=0;i<2;i++){
  Sprite *rail=sprite("sys_config_basic",700+i);
  int x=85,y=227+i*97,span=222;
  if(rail&&rail->t.data){x=rail->xy[0];y=rail->xy[1];span=rail->t.w-23;}
  layer("sys_config_gage",0,x+span*(10-settings.value[CFG_MSG+i])/10,y);
 }
 int opacity=settings.value[CFG_OPACITY];
 layer("sys_config_gage",0,390+236*opacity/100,566);
 for(int i=0;i<3;i++){
  layer("sys_config_num01",opacity%10,675-13*i,566);
  opacity/=10;if(!opacity)break;
 }
 const char *name=face->family_name?face->family_name:"Default";
 char32_t display[20]={0};
 for(int i=0;i<17&&name[i];i++)display[i]=(unsigned char)name[i]<128?name[i]:'?';
 sampleText(display,856,244,16);
 sampleText(U"メッセージ速度のサンプル",216,263,16);
 sampleText(U"オートモード速度のサンプル",216,354,16);
}
