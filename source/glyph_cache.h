// Four ways per bucket avoid evicting common glyphs in the same dialogue.
typedef struct {
 U code,age;int size,left,top,advance,w,h;
 unsigned char data[48*48];
} CachedGlyph;
static CachedGlyph glyphs[128][4];
static U glyphClock,glyphMiss;
static CachedGlyph *lookupGlyph(U code,int pt){
 CachedGlyph *base=glyphs[((code*2654435761u)>>25)^(pt&127)],*g=base;
 for(int i=0;i<4;i++){
  CachedGlyph *v=base+i;
  if(v->age&&v->code==code&&v->size==pt){v->age=++glyphClock;return v;}
  if(v->age<g->age)g=v;
 }
 glyphMiss++;
 if(FT_Load_Char(face,code,FT_LOAD_RENDER))return NULL;
 FT_GlyphSlot a=face->glyph;FT_Bitmap b=a->bitmap;
 if(b.width>48||b.rows>48)return NULL;
 g->code=code;g->size=pt;g->age=++glyphClock;
 g->w=b.width;g->h=b.rows;g->left=a->bitmap_left;g->top=a->bitmap_top;g->advance=a->advance.x>>6;
 if(b.width)for(U r=0;r<b.rows;r++)memcpy(g->data+r*b.width,b.buffer+(int)r*b.pitch,b.width);
 return g;
}
