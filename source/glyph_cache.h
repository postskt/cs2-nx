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
 FT_Face selected=face;
 FT_UInt index=FT_Get_Char_Index(selected,code);
 if(!index&&alternateFont){
  FT_Face other=face==primaryFont?alternateFont:primaryFont;
  FT_UInt fallback=FT_Get_Char_Index(other,code);
  if(fallback&&!FT_Set_Pixel_Sizes(other,0,pt)){selected=other;index=fallback;}
 }
 if(FT_Load_Glyph(selected,index,FT_LOAD_RENDER|FT_LOAD_NO_BITMAP))return NULL;
 FT_GlyphSlot a=selected->glyph;FT_Bitmap b=a->bitmap;
 if(b.width>48||b.rows>48||(b.width&&b.pixel_mode!=FT_PIXEL_MODE_GRAY))return NULL;
 g->code=code;g->size=pt;g->age=++glyphClock;
 g->w=b.width;g->h=b.rows;g->left=a->bitmap_left;g->top=a->bitmap_top;g->advance=a->advance.x>>6;
 if(b.width)for(U r=0;r<b.rows;r++)memcpy(g->data+r*b.width,b.buffer+(int)r*b.pitch,b.width);
 return g;
}
