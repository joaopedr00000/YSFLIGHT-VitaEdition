/* ////////////////////////////////////////////////////////////

File Name: ysglbuffermanager_gl1.cpp
Copyright (c) 2017 Soji Yamakawa.  All rights reserved.
http://www.ysflight.com

Redistribution and use in source and binary forms, with or without modification, 
are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, 
   this list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice, 
   this list of conditions and the following disclaimer in the documentation 
   and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" 
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, 
THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR 
PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS 
BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR 
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE 
GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) 
HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT 
LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT 
OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

//////////////////////////////////////////////////////////// */

// Native Vita GL1 VBO backend. Replaces display-list emulation for geometry,
// preserving original primitive data and fixed-function lighting/transform.
#include "ysglbuffermanager_gl1.h"
#include <algorithm>
#include <vector>
#include <cstring>
#include <cstdint>
#include <cstddef>
#include <cstdio>
namespace {
// Pack only attributes used by each mesh. Reuse a bounded upload scratch buffer.
std::vector<GLfloat> scratch;
unsigned long long uploadBytes=0;
GLenum prim(YsGL::PRIMITIVE_TYPE t){
    switch(t){
    case YsGL::POINTS:return GL_POINTS;
    case YsGL::LINES:return GL_LINES;
    case YsGL::LINE_STRIP:return GL_LINE_STRIP;
    case YsGL::LINE_LOOP:return GL_LINE_LOOP;
    case YsGL::TRIANGLES:return GL_TRIANGLES;
    case YsGL::TRIANGLE_STRIP:return GL_TRIANGLE_STRIP;
    case YsGL::TRIANGLE_FAN:return GL_TRIANGLE_FAN;
    default:return GL_POINTS;
    }
}
unsigned long long uploaded=0,draws=0,vertices=0;
unsigned long long liveBytes=0,peakBytes=0;
unsigned liveBuffers=0;
void unaccount(YsGLBufferManager::ActualBuffer::BufferSet &b){
    if(b.nVtx>0){
        liveBytes-=size_t(b.nVtx)*b.stride;
        --liveBuffers;
        b.nVtx=0;
    }
}
void release(YsGLBufferManager::ActualBuffer::BufferSet &b){
    unaccount(b);
    if(b.listIdent)glDeleteBuffers(1,&b.listIdent);
    b.listIdent=0;b.nVtx=0;
}
void upload(YsGLBufferManager::ActualBuffer *p,YsGL::PRIMITIVE_TYPE type,const YsGLVertexBuffer &v,const YsGLNormalBuffer *n,const YsGLColorBuffer *c,YSSIZE_T requested){
    const auto count=v.GetN();
    if((n&&n->GetN()!=count)||(c&&c->GetN()!=count)){
        p->PrepareDisplayList(0);
        std::fprintf(stderr,"VITA_VBO mismatched vertex attributes\n");
        return;
    }
    // GXM uses 16-bit indices in the fixed-function draw path. Keep
    // independent triangles/lines aligned and preserve strip/fan continuity.
    const GLenum mode=prim(type);
    const YSSIZE_T step=std::max<YSSIZE_T>(3,std::min<YSSIZE_T>(16380,requested));
    const YSSIZE_T limit=mode==GL_TRIANGLES?(step/3)*3:mode==GL_LINES?(step/2)*2:step;
    // Compute strip/fan expansion indices on demand instead of allocating
    // a second array. Preserve winding and line-loop closure.
    GLenum drawMode=mode;
    YSSIZE_T total=count;
    if(mode==GL_LINE_STRIP||mode==GL_LINE_LOOP){
        drawMode=GL_LINES;
        total=count>1?2*(count-1+(mode==GL_LINE_LOOP?1:0)):0;
    }else if(mode==GL_TRIANGLE_STRIP||mode==GL_TRIANGLE_FAN){
        drawMode=GL_TRIANGLES;total=count>2?3*(count-2):0;
    }
    const auto index=[&](YSSIZE_T k){
        if(mode==GL_LINE_STRIP||mode==GL_LINE_LOOP)return (k/2+(k%2))%count;
        if(mode==GL_TRIANGLE_FAN)return k%3==0?(YSSIZE_T)0:k/3+k%3;
        if(mode==GL_TRIANGLE_STRIP){
            auto triangle=k/3,corner=k%3;
            return triangle+(corner<2&&(triangle&1)?1-corner:corner);
        }
        return k;
    };
    const YSSIZE_T chunk=drawMode==GL_TRIANGLES?(limit/3)*3:drawMode==GL_LINES?(limit/2)*2:limit;
    p->PrepareDisplayList((total+chunk-1)/chunk);
    GLint old=0;glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&old);
    const unsigned stride=3+(n?3:0)+(c?4:0);
    for(YSSIZE_T k=0;k<p->bufSet.GetN();++k){
        auto &b=p->bufSet[k];
        const auto start=k*chunk,num=std::min<YSSIZE_T>(chunk,total-start);
        if(num<=0||!b.listIdent)continue;
        glBindBuffer(GL_ARRAY_BUFFER,b.listIdent);
        const size_t bytes=(size_t)num*stride*sizeof(GLfloat);
        if(!n && !c && mode==drawMode){
            // Unexpanded XYZ positions are already contiguous in YsGLVertexBuffer.
            glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)bytes,v.GetElemPointer(start),GL_STATIC_DRAW);
        }else{
            scratch.resize((size_t)num*stride);
            for(YSSIZE_T a=0;a<num;++a){
                const auto idx=index(start+a);
                GLfloat *dst=scratch.data()+a*stride;
                std::memcpy(dst,v.GetElemPointer(idx),3*sizeof(GLfloat));
                if(n)std::memcpy(dst+3,n->GetElemPointer(idx),3*sizeof(GLfloat));
                if(c)std::memcpy(dst+3+(n?3:0),c->GetElemPointer(idx),4*sizeof(GLfloat));
            }
            glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)bytes,scratch.data(),GL_STATIC_DRAW);
        }
        unaccount(b);
        b.nVtx=(GLsizei)num;b.mode=drawMode;b.hasNormal=n!=nullptr;b.hasColor=c!=nullptr;
        b.stride=stride*sizeof(GLfloat);b.normalOffset=3*sizeof(GLfloat);b.colorOffset=(3+(n?3:0))*sizeof(GLfloat);
        liveBytes+=bytes;++liveBuffers;
        peakBytes=std::max(peakBytes,liveBytes);
        ++uploaded;vertices+=num;uploadBytes+=bytes;
    }
    glBindBuffer(GL_ARRAY_BUFFER,(GLuint)old);
}
}
extern "C" unsigned long long YsVitaVboUploads(){return uploaded;}
extern "C" unsigned long long YsVitaVboDraws(){return draws;}
extern "C" unsigned long long YsVitaVboVertices(){return vertices;}
extern "C" unsigned long long YsVitaVboBytes(){return uploadBytes;}
extern "C" unsigned YsVitaVboLive(){return liveBuffers;}
extern "C" unsigned long long YsVitaVboLiveBytes(){return liveBytes;}
extern "C" unsigned long long YsVitaVboPeakBytes(){return peakBytes;}
void YsGLBufferManager::ActualBuffer::PrepareDisplayList(YSSIZE_T n){
    auto old=bufSet.GetN();
    for(auto i=n;i<old;++i)release(bufSet[i]);
    bufSet.Resize(n);
    for(auto i=old;i<n;++i)glGenBuffers(1,&bufSet[i].listIdent);
}
YsGLBufferManager::ActualBuffer *YsGLBufferManager::Unit::Create(){return new ActualBuffer;}
void YsGLBufferManager::Unit::Delete(ActualBuffer *p){
    if(p){for(auto &b:p->bufSet)release(b);delete p;}
}
YsArray<unsigned int> YsGLBufferManager::Unit::GetNativeHandle() const{
    YsArray<unsigned int> ids;
    if(bufferPtr)for(auto &b:bufferPtr->bufSet)ids.Add(b.listIdent);
    return ids;
}
YsGLBufferManager::Unit::STATE YsGLBufferManager::Unit::GetState() const{
    return bufferPtr?POPULATED:EMPTY;
}
void YsGLBufferManager::Unit::MakeVtx(YsGL::PRIMITIVE_TYPE t,const YsGLVertexBuffer &v,YSSIZE_T m){
    if(!bufferPtr)bufferPtr=Create();upload(bufferPtr,t,v,nullptr,nullptr,m);
}
void YsGLBufferManager::Unit::MakeVtxNom(YsGL::PRIMITIVE_TYPE t,const YsGLVertexBuffer &v,const YsGLNormalBuffer &n,YSSIZE_T m){
    if(!bufferPtr)bufferPtr=Create();upload(bufferPtr,t,v,&n,nullptr,m);
}
void YsGLBufferManager::Unit::MakeVtxCol(YsGL::PRIMITIVE_TYPE t,const YsGLVertexBuffer &v,const YsGLColorBuffer &c,YSSIZE_T m){
    if(!bufferPtr)bufferPtr=Create();upload(bufferPtr,t,v,nullptr,&c,m);
}
void YsGLBufferManager::Unit::MakeVtxNomCol(YsGL::PRIMITIVE_TYPE t,const YsGLVertexBuffer &v,const YsGLNormalBuffer &n,const YsGLColorBuffer &c,YSSIZE_T m){
    if(!bufferPtr)bufferPtr=Create();upload(bufferPtr,t,v,&n,&c,m);
}
void YsGLBufferManager::Unit::MakeVtxColPointSize(YsGL::PRIMITIVE_TYPE t,const YsGLVertexBuffer &v,const YsGLColorBuffer &c,const YsGLPointSizeBuffer &,YSSIZE_T m){
    // GL1 upstream also ignores per-vertex point size.
    MakeVtxCol(t,v,c,m);
}
void YsGLBufferManager::ActualBuffer::DrawPrimitive() const{
    GLint old=0;glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&old);
    glEnableClientState(GL_VERTEX_ARRAY);
    for(auto &b:bufSet){
        if(!b.listIdent||b.nVtx<=0)continue;
        glBindBuffer(GL_ARRAY_BUFFER,b.listIdent);
        glVertexPointer(3,GL_FLOAT,b.stride,nullptr);
        if(b.hasNormal){glEnableClientState(GL_NORMAL_ARRAY);glNormalPointer(GL_FLOAT,b.stride,(const void*)(uintptr_t)b.normalOffset);}
        else glDisableClientState(GL_NORMAL_ARRAY);
        if(b.hasColor){glEnableClientState(GL_COLOR_ARRAY);glColorPointer(4,GL_FLOAT,b.stride,(const void*)(uintptr_t)b.colorOffset);}
        else glDisableClientState(GL_COLOR_ARRAY);
        glDrawArrays(b.mode,0,b.nVtx);++draws;
    }
    glDisableClientState(GL_VERTEX_ARRAY);glDisableClientState(GL_NORMAL_ARRAY);glDisableClientState(GL_COLOR_ARRAY);
    // vitaGL keeps the VBO association even after disabling a client array.
    // A subsequent lit mesh with constant material can consult these slots.
    glBindBuffer(GL_ARRAY_BUFFER,0);
    glColorPointer(4,GL_FLOAT,0,nullptr);
    glNormalPointer(GL_FLOAT,0,nullptr);
    glVertexPointer(3,GL_FLOAT,0,nullptr);
    if(old)glBindBuffer(GL_ARRAY_BUFFER,(GLuint)old);
}
void YsGLBufferManager::ActualBuffer::DrawPrimitiveVtx(GLenum) const{DrawPrimitive();}
void YsGLBufferManager::ActualBuffer::DrawPrimitiveVtxNom(GLenum) const{DrawPrimitive();}
void YsGLBufferManager::ActualBuffer::DrawPrimitiveVtxCol(GLenum) const{DrawPrimitive();}
void YsGLBufferManager::ActualBuffer::DrawPrimitiveVtxNomCol(GLenum) const{DrawPrimitive();}
void YsGLBufferManager::ActualBuffer::DrawPrimitiveVtxColPointSize(GLenum) const{DrawPrimitive();}
