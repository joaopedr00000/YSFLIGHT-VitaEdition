#include <yssystemfont.h>
#include <cassert>
#include <cstdio>
#include <cstring>
int main(){
    YsSystemFontCache cache;
    assert(cache.RequestDefaultFontWithHeight(18)==YSOK);
    int w=0,h=0;assert(cache.GetTightBitmapSize(w,h,L"YSFLIGHT\nAvião")==YSOK&&w>0&&h>18);
    const unsigned char fg[]={200,150,100},bg[]={0,0,0};
    YsSystemFontTextBitmap normal,reverse,mono,gray;
    assert(cache.MakeRGBABitmap(normal,L"YSFLIGHT\nAvião",fg,bg,YSFALSE)==YSOK);
    assert(cache.MakeRGBABitmap(reverse,L"YSFLIGHT\nAvião",fg,bg,YSTRUE)==YSOK);
    assert(normal.Width()==reverse.Width()&&normal.Height()==reverse.Height());
    unsigned drawn=0,clear=0;
    for(unsigned y=0;y<normal.Height();++y){
        auto a=normal.Bitmap()+y*normal.BytePerLine();
        auto b=reverse.Bitmap()+(normal.Height()-1-y)*reverse.BytePerLine();
        assert(!std::memcmp(a,b,normal.BytePerLine()));
        for(unsigned x=0;x<normal.Width();++x){drawn+=a[4*x+3]>0;clear+=a[4*x+3]==0;}
    }
    assert(drawn>50&&clear>50);
    assert(cache.MakeSingleBitBitmap(mono,L"HUD",YSFALSE)==YSOK&&mono.BitPerPixel()==1);
    assert(cache.MakeGrayScaleAndAlphaBitmap(gray,L"HUD",255,0,YSFALSE)==YSOK&&gray.BitPerPixel()==16);
    assert(cache.RequestDefaultFontWithHeight(-1)==YSERR);
    std::printf("FONT PASS original bitmap interface pixels=%u transparent=%u\n",drawn,clear);
}
