#include "source/runtime.h"
#include <assert.h>
int main(void){
 static Page page,loaded;
 assert(initVM());
 assert(advance(&page)==1&&page.text[0]=='W');
 assert(advance(&page)==1&&page.text[0]=='P');
 assert(saveState("test.bin",&page,2));
 assert(advance(&page)==1&&page.text[0]=='E');
 int num=0;
 assert(loadState("test.bin",&loaded,&num)&&num==2&&loaded.text[0]=='P');
 assert(advance(&loaded)==1&&loaded.text[0]=='E');
 assert(advance(&loaded)==1&&loaded.text[0]=='E');
 assert(advance(&loaded)==0);
 puts("CST / save / resume / end OK");
}
