#pragma once
// Entries are chronological. Never change cur or the script cursor while browsing.
typedef struct {int first,count,top,selected;} History;
static void historyOpen(History *h,int cur,int high){
 int first=high>63?high-63:0;
 if(first>cur)first=cur;
 *h=(History){first,cur-first+1,cur-first>3?cur-first-3:0,cur-first};
}
static void historyMove(History *h,int delta){
 if(delta>=4||delta<=-4){
  int last=h->count>4?h->count-4:0;
  h->top+=delta;
  if(h->top<0)h->top=0;
  if(h->top>last)h->top=last;
 }
 int pos=h->selected+delta;
 h->selected=pos<0?0:pos>=h->count?h->count-1:pos;
 if(h->selected<h->top)h->top=h->selected;
 if(h->selected>=h->top+4)h->top=h->selected-3;
}
static int historyIndex(const History *h,int row){
 return row<0||row>=h->count?-1:(h->first+row)%64;
}
