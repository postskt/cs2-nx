// CatSystem2 dialogue coordinates use the 1024x768 design canvas.
// Rasterize each glyph once. Low byte holds stroke coverage, high byte white ink.
static int dialoguePixel(int n){return (n*15+8)/16;}
static int letterLimit=1024,autoRead;
static void dialogueRun(const U *s,int origin,int baseline,int size,int pitch,int limit){
 FT_Set_Pixel_Sizes(face,0,size);
 int x=origin,y=baseline;
 for(;limit-->0&&*s;s++){
  if(*s==10){x=origin;y+=pitch;continue;}
  CachedGlyph *g=lookupGlyph(*s,size);if(!g)continue;
  int advance=g->advance+(g->advance>0&&size<24);
  if(x+advance>1030){x=origin;y+=pitch;}
  int l=x+g->left,t=y-g->top;
  for(int j=0;j<g->h;j++)for(int i=0;i<g->w;i++){
   int a=g->data[j*g->w+i],xx=l+i,yy=t+j-512;
   if(!a||xx<162||xx>=1118||yy<2||yy>=206)continue;
   unsigned short *d=&ink[yy][xx];
   if(a>(*d>>8))*d=(*d&255)|(a<<8);
   // Rounded 2-pixel outline with a lighter outer diagonal.
   for(int v=-2;v<=2;v++)for(int u=-2;u<=2;u++){
    int r=u*u+v*v;if(r>5)continue;
    int opacity=r==5?a*2/3:a;
    unsigned short *q=&ink[yy+v][xx+u];
    if(opacity>(*q&255))*q=(*q&0xff00)|opacity;
   }
  }
  x+=advance;
 }
}
static void dialogueInk(const Page *p,int large){
 int count=0;while(count<95&&p->name[count])count++;
 int x=160+dialoguePixel(314)-count*12;
 memset(ink,0,sizeof ink);
 if(count)dialogueRun(p->name,x<164?164:x,dialoguePixel(597),24,30,96);
 dialogueRun(p->text,160+dialoguePixel(221),dialoguePixel(count?659:656),large?24:20,large?34:31,letterLimit);
}
