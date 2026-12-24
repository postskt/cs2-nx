#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>
typedef unsigned char B;
typedef uint32_t W;
static W word(const B *p){W x;memcpy(&x,p,4);return x;}
static B *readRange(FILE*f,W pos,W n){
 if(!n||n>128*1024*1024||fseek(f,pos,SEEK_SET))return NULL;
 B *p=malloc(n);if(!p||fread(p,1,n,f)!=n){free(p);return NULL;}return p;
}
// Loose overrides, then ordered plain KIF mounts. Directory entries are never written to disk.
static B *assetRead(FILE *f,W pos,W len,W *length,int target){
 if(target<0||len<8*1024*1024){B *p=readRange(f,pos,len);if(p)*length=len;return p;}
 B head[12];
 if(len>134217728||pos>UINT32_MAX-len||fseek(f,pos,SEEK_SET)||fread(head,1,12,f)!=12||
    memcmp(head,"HG-3",4)||word(head+4)!=12)return NULL;
 for(W off=12,i=0;i<512&&off<=len-8;i++){
  B h[8];
  if(fseek(f,pos+off,SEEK_SET)||fread(h,1,8,f)!=8)return NULL;
  W next=word(h),n=next?next:len-off;
  if(n<8||n>len-off)return NULL;
  if(word(h+4)==(W)target){
   B *p=malloc(n+12);if(!p)return NULL;
   memcpy(p,head,12);memcpy(p+12,h,8);
   if(fread(p+20,1,n-8,f)!=n-8){free(p);return NULL;}
   *length=n+12;return p;
  }
  if(!next)break;
  off+=next;
 }
 return NULL;
}
static B *assetTarget(const char *path,W *length,int target){
 *length=0;FILE *f=fopen(path,"rb");
 if(f){
  fseek(f,0,SEEK_END);long n=ftell(f);B *p=n>0&&n<=134217728?assetRead(f,0,n,length,target):NULL;
  fclose(f);return p;
 }
 const char *name=strrchr(path,'/');if(!name)return NULL;
 const char *ext=strrchr(name,'.');
 const char *images[]={"image01","image00",NULL};
 const char *sounds[]={"bgm","se","pcm_a","pcm_b","pcm_c","pcm_y","pcm_z",NULL};
 const char **dirs=ext&&!strcasecmp(ext,".hg3")?images:ext&&!strcasecmp(ext,".ogg")?sounds:NULL;
 if(dirs&&name-path<220&&!strchr(name+1,':')&&!strchr(name+1,92)){
  for(;*dirs;dirs++){
   char nested[400];
   snprintf(nested,sizeof nested,"%.*s/%s%s",(int)(name-path),path,*dirs,name);
   f=fopen(nested,"rb");if(!f)continue;
   fseek(f,0,SEEK_END);long n=ftell(f);B *p=n>0&&n<=134217728?assetRead(f,0,n,length,target):NULL;
   fclose(f);return p;
  }
 }
 char dir[256],file[360],entry[95];size_t m=name-path+1;if(m>220)return NULL;
 memcpy(dir,path,m);dir[m]=0;snprintf(file,sizeof file,"%smounts.txt",dir);
 FILE *list=fopen(file,"r");if(!list)return NULL;
 B *result=NULL;
 while(!result&&fscanf(list,"%94s",entry)==1){
  if(strpbrk(entry,":/\\")||strstr(entry,".."))continue;
  snprintf(file,sizeof file,"%s%s",dir,entry);f=fopen(file,"rb");if(!f)continue;
  B h[8];if(fread(h,1,8,f)==8&&!memcmp(h,"KIF\0",4)){
   W n=word(h+4);B *index=n&&n<=100000?readRange(f,8,72*n):NULL;
   if(index){
    W pos=0,len=0;
    for(W i=0;i<n;i++){
     const char *k=(char*)index+72*i;
     if(!strncasecmp(k,"__key__.dat",11)){len=0;break;}
     if(!strncasecmp(k,name+1,64)){pos=word(index+i*72+64);len=word(index+i*72+68);}
    }
    free(index);
    if(len&&pos>=8+72*n){result=assetRead(f,pos,len,length,target);}
   }
  }
  fclose(f);
 }
 fclose(list);return result;
}
B *asset_bytes(const char *path,W *length){return assetTarget(path,length,-1);}
typedef struct{B *data;W bit,end;} Bits;
static int nextBit(Bits *s){
 if(s->bit>=s->end)return -1;
 W i=s->bit++;return (s->data[i/8]>>(i%8))&1;
}
static W run(Bits*s){
 int n=0,b;while((b=nextBit(s))==0)if(++n>26)return 0;
 if(b<0)return 0;
 W v=1;while(n--){b=nextBit(s);if(b<0)return 0;v=2*v+b;}return v;
}
static int unpack(B *p,W n,B *rows,W stride,W height,W cpp){
 if(n<24)return 0;
 W packed=word(p+8),raw=word(p+12),cp=word(p+16),cl=word(p+20),total=stride*height;
 // Tiny HG-3 strips can pad the four bit planes to 1 KiB in total.
 W capacity=total<1024?1024:total;
 if(packed>n-24||cp>n-24-packed||raw>capacity||!cl||cl>capacity+32)return 0;
 B *data=malloc(raw+1),*ctrl=malloc(cl),*planes=calloc(capacity,1);int ok=0;
 uLongf a=raw+1,b=cl;
 if(!data||!ctrl||!planes||uncompress(data,&a,p+24,packed)!=Z_OK||a!=raw||
    uncompress(ctrl,&b,p+24+packed,cp)!=Z_OK||b!=cl)goto done;
 Bits bits={ctrl,0,cl*8};int literal=nextBit(&bits);
 W encoded=run(&bits);
 if(encoded!=total&&encoded!=capacity)goto done;
 W used=0;
 for(W i=0;i<encoded;literal=!literal){
  W k=run(&bits);if(!k||k>encoded-i)goto done;
  if(literal){if(k>raw-used)goto done;memcpy(planes+i,data+used,k);used+=k;}
  i+=k;
 }
 W spread[256];
 for(W i=0;i<256;i++){spread[i]=0;for(int j=0;j<4;j++)spread[i]|=((i>>(2*j))&3)<<(8*j);}
 W q=total/4;
 for(W i=0;i<q;i++){
  W v=0;for(int j=0;j<4;j++)v=(v<<2)|spread[planes[j*(encoded/4)+i]];
  for(int j=0;j<4;j++,v>>=8)rows[4*i+j]=((v&255)>>1)^-(v&1);
 }
 for(W i=cpp;i<total;i++)rows[i]+=rows[i-(i<stride?cpp:stride)];
 ok=1;
 done:free(data);free(ctrl);free(planes);return ok;
}
static W *hg3_decode_frame(B *b,W n,W frameOff,int *width,int *height,int *xy){
 W *out=NULL;B *rows=NULL;int complete=0;
 if(frameOff+68>n)return NULL;
 W off0=frameOff+8;
 if(memcmp(b+off0,"stdinfo",7)||word(b+off0+12)<40)return NULL;
 W w=word(b+off0+16),h=word(b+off0+20),depth=word(b+off0+24),cpp=depth/8;
 W ox=word(b+off0+28),oy=word(b+off0+32),cw=word(b+off0+36),ch=word(b+off0+40);
 if(!cw)cw=w;
 if(!ch)ch=h;
 if(!w||!h||cw>8192||ch>8192||cw*ch>8388608||w>cw||h>ch||ox>cw-w||oy>ch-h||(depth!=24&&depth!=32))return NULL;
 if(xy){xy[0]=ox;xy[1]=oy;xy[2]=cw;xy[3]=ch;cw=w;ch=h;ox=oy=0;}
 W stride=(w*cpp+3)&~3u;
 rows=malloc(stride*h);out=calloc(cw*ch,4);if(!rows||!out)goto done;
 W filled=0;
 for(W off=off0;off<=n-16;){
  W step=word(b+off+8),len=word(b+off+12);if(len>n-off-16)goto done;
  if(!memcmp(b+off,"img0",4)){
   B *p=b+off+16;if(len<24||word(p)!=filled)goto done;
   W lines=word(p+4);if(!lines||lines>h-filled||!unpack(p,len,rows+stride*filled,stride,lines,cpp))goto done;
   filled+=lines;
  }
  if(!step)break;
  if(step<16+len||step>n-off)goto done;
  off+=step;
 }
 if(filled!=h)goto done;
 for(W y=0;y<h;y++)for(W x=0;x<w;x++){
  B *p=rows+(h-1-y)*stride+x*cpp;
  out[(oy+y)*cw+ox+x]=p[2]|(p[1]<<8)|(p[0]<<16)|((W)(cpp==4?p[3]:255)<<24);
 }
 *width=cw;*height=ch;complete=1;
 done:free(rows);if(!complete){free(out);out=NULL;}return out;
}
W *hg3_region(const char *path,int targetId,int *width,int *height,int *xy){
 W n;B *b=assetTarget(path,&n,targetId);if(!b)return NULL;
 W *out=NULL;
 if(n<76||memcmp(b,"HG-3",4)||word(b+4)!=12){free(b);return NULL;}
 W pos=12;
 for(int idx=0;pos+16<=n&&idx<512;idx++){
  W nextOff=word(b+pos),tagId=word(b+pos+4);
  if(targetId<0||tagId==(W)targetId){
   out=hg3_decode_frame(b,n,pos,width,height,xy);
   break;
  }
  if(!nextOff||nextOff>n-pos)break;
  pos+=nextOff;
 }
 free(b);return out;
}
W *hg3_frame(const char *path,int id,int *w,int *h){
 return hg3_region(path,id,w,h,NULL);
}
W *hg3(const char *path,int *width,int *height){
 return hg3_frame(path,-1,width,height);
}
