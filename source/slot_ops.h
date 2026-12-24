#pragma once
#include <errno.h>
#include <sys/stat.h>
enum { SLOT_DELETE=1,SLOT_MOVE,SLOT_COPY };
static int slotExists(const char *name){
 struct stat st;
 if(!stat(name,&st))return S_ISREG(st.st_mode)?1:-1;
 return errno==ENOENT?0:-1;
}
static int slotClone(const char *src,const char *dst){
 FILE *in=fopen(src,"rb");if(!in)return 0;
 FILE *out=fopen(dst,"wb");if(!out){fclose(in);return 0;}
 unsigned char buf[4096];size_t n;int ok=1;
 while((n=fread(buf,1,sizeof buf,in)))if(fwrite(buf,1,n,out)!=n){ok=0;break;}
 if(ferror(in))ok=0;
 fclose(in);if(fclose(out))ok=0;
 if(!ok)remove(dst);
 return ok;
}
#ifndef SLOT_RENAME
#define SLOT_RENAME rename
#endif
// Stage the whole set before replacing anything. Reverse completed renames on error.
static int slotApply(int op,int src,int dst,int replace){
 if(op<1||op>3||(unsigned)src>=90||(op!=SLOT_DELETE&&((unsigned)dst>=90||src==dst)))return 0;
 char a[128],b[128],name[3][4][160];
 slotPath(a,src);slotPath(b,op==SLOT_DELETE?src:dst);
 const char *suffix[]={"",".ui",".bak"};
 int has[3][2],made[3]={0},count=0;
 const char *from[9],*to[9];
 for(int i=0;i<3;i++){
  snprintf(name[i][0],160,"%s%s",a,suffix[i]);
  snprintf(name[i][1],160,"%s%s",b,suffix[i]);
  snprintf(name[i][2],160,"%s%s.pending",b,suffix[i]);
  snprintf(name[i][3],160,"%s%s.retired",b,suffix[i]);
  for(int j=0;j<2;j++)if((has[i][j]=slotExists(name[i][j]))<0)return 0;
  if(slotExists(name[i][2])||slotExists(name[i][3]))return 0;
  if(op!=SLOT_DELETE&&!replace&&has[i][1])return 0;
 }
 if(!has[0][0])return 0;
 if(op==SLOT_COPY)for(int i=0;i<3;i++)if(has[i][0]){
  if(!slotClone(name[i][0],name[i][2]))goto fail;
  made[i]=1;
 }
 for(int phase=0;phase<3;phase++)for(int i=0;i<3;i++){
  int x,y;
  if(phase==0&&has[i][1]){x=1;y=3;}
  else if(phase==1&&op!=SLOT_DELETE&&has[i][0]){x=op==SLOT_COPY?2:0;y=1;}
  else if(phase==2&&op==SLOT_MOVE&&has[i][1]){x=3;y=0;}
  else continue;
  if(SLOT_RENAME(name[i][x],name[i][y]))goto fail;
  from[count]=name[i][x];to[count++]=name[i][y];
 }
 if(op!=SLOT_MOVE)for(int i=0;i<3;i++)if(has[i][1])remove(name[i][3]);
 return 1;
fail:
 while(count){--count;if(rename(to[count],from[count]))return 0;}
 for(int i=0;i<3;i++)if(made[i])remove(name[i][2]);
 return 0;
}
