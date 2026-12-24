#include <stdio.h>
#include <assert.h>
static void slotPath(char *p,int i){snprintf(p,128,"slot%02d.bin",i+1);}
static int failure;
static int checked(const char *a,const char *b){return --failure==0?-1:rename(a,b);}
#define SLOT_RENAME checked
#include "source/slot_ops.h"
static void check(int index,int value,int write){
 const char *ext[]={"",".ui",".bak"};
 for(int i=0;i<3;i++){
  char path[64];snprintf(path,sizeof path,"slot%02d.bin%s",index+1,ext[i]);
  if(!value){assert(!slotExists(path));continue;}
  FILE *f=fopen(path,write?"wb":"rb");assert(f);
  if(write)fputc(value+i,f);else assert(fgetc(f)==value+i);
  assert(!fclose(f));
 }
}
int main(void){
 check(0,0,0);check(1,0,0);check(89,0,0);
 check(0,10,1);check(1,20,1);
 for(int op=1;op<=3;op++)for(int k=1;k<=(op==1?3:op==2?9:6);k++){
  failure=k;assert(!slotApply(op,0,1,1));check(0,10,0);check(1,20,0);
 }
 failure=-1;
 assert(!slotApply(SLOT_COPY,0,1,0)&&!slotApply(SLOT_MOVE,0,0,1));
 assert(slotApply(SLOT_MOVE,0,1,1));check(0,20,0);check(1,10,0);
 assert(slotApply(SLOT_COPY,1,0,1));check(0,10,0);check(1,10,0);
 assert(slotApply(SLOT_DELETE,0,0,0));check(0,0,0);
 assert(slotApply(SLOT_MOVE,1,89,0));check(1,0,0);check(89,10,0);
 assert(slotApply(SLOT_COPY,89,0,0));check(0,10,0);check(89,10,0);
 puts("Slot exchange / copy / delete / 18 rollback points OK");
}
