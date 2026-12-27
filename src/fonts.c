/* Host tool. Store proportional ASCII glyphs for a small offline framebuffer. */
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    FT_Library lib;
    if (argc != 3 || FT_Init_FreeType(&lib)) return 1;
    const unsigned size[] = {27,34,41,74};
    for (unsigned i=0; i<4; i++) {
        FT_Face font;
        if (FT_New_Face(lib,argv[(i==1)?1:2],0,&font) ||
            FT_Set_Pixel_Sizes(font,0,size[i])) return 2;
        for (int c=32;c<127;c++) {
            if (FT_Load_Char(font,c,FT_LOAD_RENDER)) return 3;
            FT_GlyphSlot g=font->glyph;
            FT_Bitmap b=g->bitmap;
            if (b.width>127 || b.rows>127 || g->advance.x/64>127) return 4;
            putchar(b.width); putchar(b.rows); putchar(g->bitmap_left);
            putchar(g->bitmap_top); putchar(g->advance.x/64);
            for(unsigned y=0;y<b.rows;y++)
                fwrite(b.buffer+y*b.pitch,1,b.width,stdout);
        }
        FT_Done_Face(font);
    }
    FT_Done_FreeType(lib);
    return ferror(stdout);
}
