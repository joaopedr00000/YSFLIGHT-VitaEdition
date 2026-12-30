// Compatibility for the original GL1 raster text and bitmap paths.
// Render actual glyph bits and pixel images; no stubbed successful draws.
// Virtual 256-entry font lists avoid exhausting vitaGL's native list table.
#include <vitaGL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <limits>
#include <vector>
namespace {
struct Raster {float x=0,y=0,z=0;float col[4]={1,1,1,1};bool valid=false;} raster;
struct Run {uint16_t x,y,w,h;};
struct Glyph {
    int w=0,h=0;float xo=0,yo=0,xm=0,ym=0;
    std::vector<unsigned char> bits;
    std::vector<Run> runs;
};
std::map<GLuint,Glyph> glyphs;
std::map<GLuint,int> ranges;
std::set<GLuint> nativeAllocated,nativeDefined;
bool rejectedRecording=false;
unsigned listWarnings=0;
void warnList(const char *op,GLuint id){if(listWarnings++<24)std::fprintf(stderr,"VITA_LIST %s id=%u\n",op,id);}
GLuint nextVirtual=0x10000, recording=0, base=0;
bool virtualRecording=false, executeRecording=false;
int unpackAlignment=4,unpackRowLength=0;
constexpr GLenum kUnpackLsb=0x0CF1;
bool lsb=false;
void mul(const GLfloat *m,const float *a,float *b){
    for(int r=0;r<4;++r){b[r]=0;for(int c=0;c<4;++c)b[r]+=m[4*c+r]*a[c];}
}
void pos(double x,double y,double z){
    GLfloat m[16]={},p[16]={};
    GLint v[4]={};glGetFloatv(GL_MODELVIEW_MATRIX,m);glGetFloatv(GL_PROJECTION_MATRIX,p);glGetIntegerv(GL_VIEWPORT,v);
    float a[4]={(float)x,(float)y,(float)z,1},b[4],c[4];mul(m,a,b);mul(p,b,c);
    raster.valid=c[3]>0&&std::isfinite(c[3])&&std::abs(c[0])<=c[3]&&std::abs(c[1])<=c[3]&&std::abs(c[2])<=c[3];
    if(!raster.valid)return;
    raster.x=v[0]+(c[0]/c[3]+1)*v[2]*.5f;
    raster.y=v[1]+(c[1]/c[3]+1)*v[3]*.5f;
    raster.z=c[2]/c[3];
    glGetFloatv(GL_CURRENT_COLOR,raster.col);
}
struct Screen {
    GLint matrix=GL_MODELVIEW, viewport[4]={},binding=0,env=GL_MODULATE;
    GLfloat color[4]={1,1,1,1};
    GLenum caps[4]={GL_LIGHTING,GL_FOG,GL_CULL_FACE,GL_TEXTURE_2D};
    GLboolean enabled[4]={};
    bool valid=false;
    explicit Screen(bool textured){
        glGetIntegerv(GL_VIEWPORT,viewport);
        if(viewport[2]<=0||viewport[3]<=0)return;
        glGetIntegerv(GL_MATRIX_MODE,&matrix);
        glGetFloatv(GL_CURRENT_COLOR,color);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);
        glGetTexEnviv(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,&env);
        for(int i=0;i<4;++i){enabled[i]=glIsEnabled(caps[i]);glDisable(caps[i]);}
        if(textured){glEnable(GL_TEXTURE_2D);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);}
        glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(viewport[0],viewport[0]+viewport[2],viewport[1],viewport[1]+viewport[3],-1,1);
        glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
        glMatrixMode(GL_TEXTURE);glPushMatrix();glLoadIdentity();glMatrixMode(GL_MODELVIEW);
        valid=true;
    }
    ~Screen(){
        if(!valid)return;
        glMatrixMode(GL_TEXTURE);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(matrix);
        glBindTexture(GL_TEXTURE_2D,binding);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,env);
        for(int i=0;i<4;++i){if(enabled[i])glEnable(caps[i]);else glDisable(caps[i]);}
        glColor4f(color[0],color[1],color[2],color[3]);
    }
};
void rect(float x,float y,float w,float h){
    const float z=-raster.z;
    glVertex3f(x,y,z);glVertex3f(x+w,y,z);glVertex3f(x+w,y+h,z);glVertex3f(x,y+h,z);
}
// vitaGL indexes each quad as two triangles. Keep each batch bounded.
struct GlyphBatch {
    unsigned runs=0;
    void add(float x,float y,int width,int height=1){
        if(!runs)glBegin(GL_QUADS);
        rect(x,y,width,height);
        if(++runs==256){glEnd();runs=0;}
    }
    ~GlyphBatch(){if(runs)glEnd();}
};
static void cacheRuns(Glyph &g){
    // Compile fixed fonts once. Large, one-off bitmaps use the streaming path.
    if(g.bits.empty() || g.w>64 || g.h>64)return;
    const int stride=(g.w+7)/8;
    for(int y=0;y<g.h;++y){
        const auto set=[&](int x){return g.bits[y*stride+x/8]&(0x80>>(x%8));};
        for(int x=0;x<g.w;){
            if(!set(x)){++x;continue;}
            const int start=x++;
            while(x<g.w && set(x))++x;
            const auto width=x-start;
            if(!g.runs.empty()){
                auto &last=g.runs.back();
                if(last.x==start && last.w==width && last.y+last.h==y){++last.h;continue;}
            }
            g.runs.push_back({uint16_t(start),uint16_t(y),uint16_t(width),1});
        }
    }
    g.bits.clear();
}
void emitGlyph(const Glyph &g,GlyphBatch &batch){
    if(!raster.valid)return;
    for(const auto &run:g.runs)
        batch.add(raster.x-g.xo+run.x,raster.y-g.yo+run.y,run.w,run.h);
    if(g.w>0&&g.h>0&&!g.bits.empty()){
        {
            const int stride=(g.w+7)/8;
            for(int y=0;y<g.h;++y){
                int x=0;
                while(x<g.w){
                    while(x<g.w&&!(g.bits[y*stride+x/8]&(0x80>>(x%8))))++x;
                    int a=x;
                    while(x<g.w&&(g.bits[y*stride+x/8]&(0x80>>(x%8))))++x;
                    if(x>a)batch.add(raster.x-g.xo+a,raster.y-g.yo+y,x-a);
                }
            }
        }
    }
    raster.x+=g.xm;raster.y+=g.ym;
}
void drawGlyph(const Glyph &g){
    if(!raster.valid)return;
    Screen state(false);if(!state.valid)return;
    glColor4f(raster.col[0],raster.col[1],raster.col[2],raster.col[3]);
    GlyphBatch batch;
    emitGlyph(g,batch);
}
bool isVirtual(GLuint id){
    auto it=ranges.upper_bound(id);if(it==ranges.begin())return false;--it;
    return id-it->first<(GLuint)it->second;
}
}
extern "C" {
void __real_glPixelStorei(GLenum,GLint);
void __real_glGetIntegerv(GLenum,GLint*);
void __wrap_glGetIntegerv(GLenum p,GLint *v){if(p==0x0B32 && v){*v=(GLint)base;return;}__real_glGetIntegerv(p,v);}
void __real_glNewList(GLuint,GLenum);void __real_glEndList();
GLuint __real_glGenLists(GLsizei);void __real_glDeleteLists(GLuint,GLsizei);
void __real_glListBase(GLuint);void __real_glCallList(GLuint);
void __real_glCallLists(GLsizei,GLenum,const void *);
void __wrap_glPixelStorei(GLenum p,GLint v){
    if(p==GL_UNPACK_ALIGNMENT&&(v==1||v==2||v==4||v==8))unpackAlignment=v;
    if(p==GL_UNPACK_ROW_LENGTH&&v>=0)unpackRowLength=v;
    if(p==kUnpackLsb){lsb=v!=0;return;}
    __real_glPixelStorei(p,v);
}
void glRasterPos2i(GLint x,GLint y){pos(x,y,0);}
void glRasterPos2d(GLdouble x,GLdouble y){pos(x,y,0);}
void glRasterPos2f(GLfloat x,GLfloat y){pos(x,y,0);}
void glRasterPos3d(GLdouble x,GLdouble y,GLdouble z){pos(x,y,z);}
void glRasterPos3f(GLfloat x,GLfloat y,GLfloat z){pos(x,y,z);}
void glRasterPos3dv(const GLdouble *v){pos(v[0],v[1],v[2]);}
void glRasterPos3fv(const GLfloat *v){pos(v[0],v[1],v[2]);}
void glBitmap(GLsizei w,GLsizei h,GLfloat xo,GLfloat yo,GLfloat xm,GLfloat ym,const GLubyte *data){
    if(rejectedRecording||w<0||h<0||w>4096||h>4096)return;
    Glyph g;g.w=w;g.h=h;g.xo=xo;g.yo=yo;g.xm=xm;g.ym=ym;
    if(w&&h&&data){
        int stride=(w+7)/8,raw=(unpackRowLength>0?unpackRowLength:w)+7;raw/=8;
        raw=(raw+unpackAlignment-1)&~(unpackAlignment-1);
        if(raw<stride)return;
        g.bits.resize((size_t)stride*h);
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            int mask=lsb?(1<<(x%8)):(0x80>>(x%8));
            if(data[y*raw+x/8]&mask)g.bits[y*stride+x/8]|=0x80>>(x%8);
        }
    }
    if(virtualRecording){cacheRuns(g);glyphs[recording]=g;if(executeRecording)drawGlyph(g);}
    else drawGlyph(g);
}
GLuint __wrap_glGenLists(GLsizei n){
    if(n<=0)return 0;
    if(n==256){
        if(nextVirtual>std::numeric_limits<GLuint>::max()-256)return 0;
        auto id=nextVirtual;nextVirtual+=n;ranges[id]=n;return id;
    }
    // Native VitaGL has a fixed table. Never ask for an impossible range.
    if(n>512 || nativeAllocated.size()+size_t(n)>512){warnList("allocation-limit",n);return 0;}
    auto id=__real_glGenLists(n);
    if(!id||id>512||unsigned(n)>513-id){warnList("allocation-failed",id);return 0;}
    for(int k=0;k<n;++k)nativeAllocated.insert(id+k);
    return id;
}
void __wrap_glNewList(GLuint id,GLenum mode){
    virtualRecording=isVirtual(id);recording=id;executeRecording=mode==GL_COMPILE_AND_EXECUTE;
    rejectedRecording=!virtualRecording&&!nativeAllocated.count(id);
    if(rejectedRecording){warnList("undefined-recording",id);return;}
    if(virtualRecording){glyphs.erase(id);return;}
    // VitaGL records geometry; don't allow list-base to affect direct dispatch.
    __real_glListBase(0);
    __real_glNewList(id,mode);
}
void __wrap_glEndList(){
    if(!virtualRecording&&!rejectedRecording&&recording){
        __real_glEndList();nativeDefined.insert(recording);
    }
    virtualRecording=false;rejectedRecording=false;recording=0;
}
void __wrap_glDeleteLists(GLuint id,GLsizei n){
    if(n<=0)return;
    if(isVirtual(id)){
        auto it=ranges.upper_bound(id);--it;
        const auto limit=std::min<uint64_t>(uint64_t(id)+n,uint64_t(it->first)+it->second);
        for(uint64_t k=id;k<limit;++k)glyphs.erase(GLuint(k));
        if(id==it->first&&n>=it->second)ranges.erase(it);
        return;
    }
    // VitaGL's delete walks a raw array without bounds checks.
    for(uint64_t k=id;k<uint64_t(id)+n&&k<=512;++k){
        if(nativeAllocated.erase(GLuint(k))){
            __real_glDeleteLists(GLuint(k),1);nativeDefined.erase(GLuint(k));
        }
    }
}
GLboolean glIsList(GLuint id){return (glyphs.count(id)||nativeDefined.count(id))?GL_TRUE:GL_FALSE;}
void __wrap_glListBase(GLuint id){base=id;__real_glListBase(0);}
void __wrap_glCallList(GLuint id){
    if(isVirtual(id)){auto it=glyphs.find(id);if(it!=glyphs.end())drawGlyph(it->second);return;}
    // OpenGL specifies that an undefined display list is ignored. VitaGL's
    // raw glCallList indexes list + dlist_offs - 1, even for direct calls.
    if(!nativeDefined.count(id)){warnList("undefined-call",id);return;}
    __real_glListBase(0);
    __real_glCallList(id);
}
void __wrap_glCallLists(GLsizei n,GLenum type,const void *p){
    if(n<=0||!p)return;
    // Resolve offsets once here, including virtual glyphs; never call the
    // unsafe native glCallLists implementation, which bypasses this wrapper.
    // The common font list path shares one screen setup per bounded chunk.
    // Native/non-font list calls retain their original dispatch.
    if(type==GL_UNSIGNED_BYTE && isVirtual(base) && raster.valid){
        Screen state(false);if(!state.valid)return;
        glColor4f(raster.col[0],raster.col[1],raster.col[2],raster.col[3]);
        GlyphBatch batch;
        for(int i=0;i<n;++i){
            const auto id=base+((const uint8_t*)p)[i];
            auto it=glyphs.find(id);
            if(it==glyphs.end())continue;
            emitGlyph(it->second,batch);
        }
        return;
    }
    for(int i=0;i<n;++i){
        int64_t offset=0;
        switch(type){
        case GL_BYTE: offset=((const int8_t*)p)[i];break;
        case GL_UNSIGNED_BYTE: offset=((const uint8_t*)p)[i];break;
        case GL_SHORT: {int16_t v;std::memcpy(&v,(const char*)p+2*i,2);offset=v;break;}
        case GL_UNSIGNED_SHORT: {uint16_t v;std::memcpy(&v,(const char*)p+2*i,2);offset=v;break;}
        case GL_INT: {int32_t v;std::memcpy(&v,(const char*)p+4*i,4);offset=v;break;}
        case GL_UNSIGNED_INT: {uint32_t v;std::memcpy(&v,(const char*)p+4*i,4);offset=v;break;}
        case GL_FLOAT: {float v;std::memcpy(&v,(const char*)p+4*i,4);if(!std::isfinite(v)||v>=4294967296.0||v<-4294967296.0)continue;offset=int64_t(v);break;}
        default:warnList("unsupported-index-type",type);return;
        }
        const int64_t id=int64_t(base)+offset;
        if(id<=0||id>std::numeric_limits<GLuint>::max()){warnList("invalid-index",base);continue;}
        __wrap_glCallList(GLuint(id));
    }
}
void glDrawPixels(GLsizei w,GLsizei h,GLenum format,GLenum type,const GLvoid *pixels){
    if(!raster.valid||!pixels||w<=0||h<=0||w>4096||h>4096)return;
    if(type!=GL_UNSIGNED_BYTE||(format!=GL_RGBA&&format!=GL_RGB)){
        std::fprintf(stderr,"YSFLIGHT raster: unsupported pixel format %u type %u\n",format,type);return;
    }
    int bpp=format==GL_RGBA?4:3;
    const uint64_t row=unpackRowLength>0?unpackRowLength:w;
    const uint64_t stride=(row*bpp+unpackAlignment-1)&~uint64_t(unpackAlignment-1);
    if(row<uint64_t(w)||stride*h>std::numeric_limits<size_t>::max())return;
    std::vector<unsigned char> rgba;
    auto src=(const unsigned char*)pixels;
    if(bpp!=4 || stride!=size_t(w)*4){
        rgba.resize((size_t)w*h*4);
        for(int y=0;y<h;++y){
            const auto *s=src+(size_t)y*(size_t)stride;
            auto *d=rgba.data()+(size_t)y*w*4;
            if(bpp==4){std::memcpy(d,s,size_t(w)*4);continue;}
            for(int x=0;x<w;++x,s+=3,d+=4){
                d[0]=s[0];d[1]=s[1];d[2]=s[2];d[3]=255;
            }
        }
        src=rgba.data();
    }
    Screen state(true);if(!state.valid)return;
    GLuint tex=0;glGenTextures(1,&tex);if(!tex)return;
    glBindTexture(GL_TEXTURE_2D,tex);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    __real_glPixelStorei(GL_UNPACK_ROW_LENGTH,0);__real_glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,src);
    __real_glPixelStorei(GL_UNPACK_ALIGNMENT,unpackAlignment);__real_glPixelStorei(GL_UNPACK_ROW_LENGTH,unpackRowLength);
    float x=raster.x,y=raster.y,z=-raster.z;
    glBegin(GL_TRIANGLE_FAN);
    glTexCoord2f(0,0);glVertex3f(x,y,z);glTexCoord2f(1,0);glVertex3f(x+w,y,z);
    glTexCoord2f(1,1);glVertex3f(x+w,y+h,z);glTexCoord2f(0,1);glVertex3f(x,y+h,z);
    glEnd();glDeleteTextures(1,&tex);
}
}
