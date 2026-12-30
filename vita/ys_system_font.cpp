// FreeType implementation of the original YsSystemFontCache interface.
// Keep the original bitmap layout (1-bit, gray+alpha, RGBA), without X11.
#include <yssystemfont.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <algorithm>
#include <cstdint>
#include <vector>
#include <new>
#include <cstdio>
#ifndef YSFLIGHT_FONT_PATH
#define YSFLIGHT_FONT_PATH "app0:/fonts/DejaVuSans.ttf"
#endif
class YsSystemFontCache::InternalData {
public:
    FT_Library lib=nullptr;
    FT_Face face=nullptr;
    int lineHeight=0,ascent=0;
    InternalData(){
        if(FT_Init_FreeType(&lib)==0){
            // Share the immutable font image, keep mutable glyph slots separate.
            static const auto font=[]{
                std::vector<FT_Byte> bytes;
                if(auto f=std::fopen(YSFLIGHT_FONT_PATH,"rb")){
                    if(!std::fseek(f,0,SEEK_END)){
                        const auto size=std::ftell(f);
                        if(size>0 && size<=2*1024*1024 && !std::fseek(f,0,SEEK_SET)){
                            bytes.resize(size);
                            if(std::fread(bytes.data(),1,size,f)!=bytes.size())bytes.clear();
                        }
                    }
                    std::fclose(f);
                }
                return bytes;
            }();
            if((!font.empty() && !FT_New_Memory_Face(lib,font.data(),font.size(),0,&face))
                || !FT_New_Face(lib,YSFLIGHT_FONT_PATH,0,&face))set(16);
        }
    }
    ~InternalData(){if(face)FT_Done_Face(face);if(lib)FT_Done_FreeType(lib);}
    YSRESULT set(int h){
        if(!face || h<4 || h>128 || FT_Set_Pixel_Sizes(face,0,h)) return YSERR;
        lineHeight=std::max(h,(int)((face->size->metrics.height+63)>>6));
        ascent=(int)((face->size->metrics.ascender+63)>>6);
        return YSOK;
    }
    FT_UInt glyph(wchar_t c) const {
        auto g=FT_Get_Char_Index(face,(FT_ULong)c);
        if(!g)g=FT_Get_Char_Index(face,0xfffd);
        if(!g)g=FT_Get_Char_Index(face,'?');
        return g;
    }
    bool size(const wchar_t *s,int &w,int &h) const {
        w=h=0;
        if(!s || !*s)return true;
        if(!face || !lineHeight)return false;
        int x=0,lines=1,minx=0,maxx=0;
        for(;*s;++s){
            if(*s=='\n'){x=0;++lines;if(lines>128)return false;continue;}
            if(FT_Load_Glyph(face,glyph(*s),FT_LOAD_RENDER))return false;
            auto g=face->glyph;
            minx=std::min(minx,x+g->bitmap_left);
            maxx=std::max(maxx,x+g->bitmap_left+(int)g->bitmap.width);
            x+=(int)((g->advance.x+32)>>6);
            maxx=std::max(maxx,x);
            if(maxx-minx>4096)return false;
        }
        w=std::max(1,maxx-minx);h=lines*lineHeight;
        return h>0 && h<=4096 && (int64_t)w*h<=4*1024*1024;
    }
    unsigned char *bitmap(unsigned &w,unsigned &h,unsigned &stride,const wchar_t *s,int bpp,
        const unsigned char *fg,const unsigned char *bg,YSBOOL reverse) const {
        int wi,hi;
        if(!size(s,wi,hi)||wi<=0||hi<=0)return nullptr;
        // Calculate left overhang separately so italics/negative bearings are not clipped.
        int minx=0,x=0;
        for(auto p=s;*p;++p){
            if(*p=='\n'){x=0;continue;}
            if(FT_Load_Glyph(face,glyph(*p),FT_LOAD_RENDER))return nullptr;
            minx=std::min(minx,x+face->glyph->bitmap_left);
            x+=(int)((face->glyph->advance.x+32)>>6);
        }
        w=(unsigned)((wi+3)&~3);h=(unsigned)hi;
        stride=bpp==1?((w+31)&~31)/8:w*(bpp/8);
        std::vector<unsigned char> alpha((size_t)w*h,0);
        int line=0;x=-minx;
        for(auto p=s;*p;++p){
            if(*p=='\n'){++line;x=-minx;continue;}
            if(FT_Load_Glyph(face,glyph(*p),FT_LOAD_RENDER))return nullptr;
            auto g=face->glyph;const auto &b=g->bitmap;
            if(b.pixel_mode!=FT_PIXEL_MODE_GRAY && b.pixel_mode!=FT_PIXEL_MODE_MONO && b.rows)return nullptr;
            for(unsigned j=0;j<b.rows;++j)for(unsigned i=0;i<b.width;++i){
                int dx=x+g->bitmap_left+i,dy=line*lineHeight+ascent-g->bitmap_top+j;
                if(dx<0||dy<0||dx>=(int)w||dy>=(int)h)continue;
                const auto *row=b.buffer+(b.pitch>=0?j:b.rows-1-j)*(size_t)(b.pitch>=0?b.pitch:-b.pitch);
                unsigned char a=b.pixel_mode==FT_PIXEL_MODE_MONO?(row[i/8]&(0x80>>(i%8))?255:0):row[i];
                if(reverse==YSTRUE)dy=h-1-dy;
                auto &v=alpha[(size_t)dy*w+dx];v=std::max(v,a);
            }
            x+=(int)((g->advance.x+32)>>6);
        }
        auto data=new(std::nothrow) unsigned char[(size_t)stride*h]();
        if(!data)return nullptr;
        for(unsigned j=0;j<h;++j)for(unsigned i=0;i<w;++i){
            auto a=alpha[(size_t)j*w+i];auto *row=data+(size_t)j*stride;
            const unsigned char *col=a?fg:bg;
            if(bpp==1){if(a>=128)row[i/8]|=0x80>>(i%8);}
            else if(bpp==16){row[2*i]=col[0];row[2*i+1]=a;}
            else {row[4*i]=col[0];row[4*i+1]=col[1];row[4*i+2]=col[2];row[4*i+3]=a;}
        }
        return data;
    }
};
YsSystemFontCache::YsSystemFontCache():internal(new InternalData){}
YsSystemFontCache::~YsSystemFontCache(){delete internal;}
YSRESULT YsSystemFontCache::RequestDefaultFont(){return internal->set(16);}
YSRESULT YsSystemFontCache::RequestDefaultFontWithHeight(int h){return internal->set(h);}
YSRESULT YsSystemFontCache::GetTightBitmapSize(int &w,int &h,const wchar_t s[]) const {return internal->size(s,w,h)?YSOK:YSERR;}
YSRESULT YsSystemFontCache::MakeSingleBitBitmap(YsSystemFontTextBitmap &b,const wchar_t s[],YSBOOL r) const {
    unsigned w,h,st;const unsigned char fg[]={255,255,255},bg[]={0,0,0};
    auto d=internal->bitmap(w,h,st,s,1,fg,bg,r);if(!d)return YSERR;b.SetBitmap(w,h,st,1,d);return YSOK;
}
YSRESULT YsSystemFontCache::MakeRGBABitmap(YsSystemFontTextBitmap &b,const wchar_t s[],const unsigned char fg[3],const unsigned char bg[3],YSBOOL r) const {
    unsigned w,h,st;auto d=internal->bitmap(w,h,st,s,32,fg,bg,r);if(!d)return YSERR;b.SetBitmap(w,h,st,32,d);return YSOK;
}
YSRESULT YsSystemFontCache::MakeGrayScaleAndAlphaBitmap(YsSystemFontTextBitmap &b,const wchar_t s[],unsigned char f,unsigned char g,YSBOOL r) const {
    unsigned w,h,st;const unsigned char fg[]={f,f,f},bg[]={g,g,g};
    auto d=internal->bitmap(w,h,st,s,16,fg,bg,r);if(!d)return YSERR;b.SetBitmap(w,h,st,16,d);return YSOK;
}
