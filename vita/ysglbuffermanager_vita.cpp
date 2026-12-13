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
struct Vertex { GLfloat p[3], n[3], c[4]; };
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
void release(YsGLBufferManager::ActualBuffer::BufferSet &b){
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
    // Convert connected primitive modes into independent primitives before
    // chunking so the geometry is identical even across a buffer boundary.
    std::vector<YSSIZE_T> indices;
    GLenum drawMode=mode;
    if(mode==GL_LINE_STRIP||mode==GL_LINE_LOOP){
        drawMode=GL_LINES;
        for(YSSIZE_T i=1;i<count;++i){indices.push_back(i-1);indices.push_back(i);}
        if(mode==GL_LINE_LOOP&&count>1){indices.push_back(count-1);indices.push_back(0);}
    }else if(mode==GL_TRIANGLE_STRIP||mode==GL_TRIANGLE_FAN){
        drawMode=GL_TRIANGLES;
        for(YSSIZE_T i=2;i<count;++i){
            if(mode==GL_TRIANGLE_FAN){indices.push_back(0);indices.push_back(i-1);}
            else if(i&1){indices.push_back(i-1);indices.push_back(i-2);}
            else {indices.push_back(i-2);indices.push_back(i-1);}
            indices.push_back(i);
        }
    }
    const bool converted=mode!=drawMode;
    const YSSIZE_T total=converted?(YSSIZE_T)indices.size():count;
    const YSSIZE_T chunk=drawMode==GL_TRIANGLES?(limit/3)*3:drawMode==GL_LINES?(limit/2)*2:limit;
    p->PrepareDisplayList((total+chunk-1)/chunk);
    GLint old=0;glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&old);
    for(YSSIZE_T k=0;k<p->bufSet.GetN();++k){
        auto &b=p->bufSet[k];
        const auto start=k*chunk, num=std::min<YSSIZE_T>(chunk,total-start);
        if(num<=0)continue;
        std::vector<Vertex> data((size_t)num);
        for(YSSIZE_T i=0;i<num;++i){
            auto idx=converted?indices[start+i]:start+i;
            auto &d=data[i];
            std::memcpy(d.p,v.GetElemPointer(idx),sizeof(d.p));
            if(n)std::memcpy(d.n,n->GetElemPointer(idx),sizeof(d.n));
            if(c)std::memcpy(d.c,c->GetElemPointer(idx),sizeof(d.c));
        }
        glBindBuffer(GL_ARRAY_BUFFER,b.listIdent);
        glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(data.size()*sizeof(Vertex)),data.data(),GL_STATIC_DRAW);
        b.nVtx=(GLsizei)num;b.mode=drawMode;b.hasNormal=n!=nullptr;b.hasColor=c!=nullptr;
        ++uploaded;vertices+=num;
    }
    glBindBuffer(GL_ARRAY_BUFFER,(GLuint)old);
}
}
extern "C" unsigned long long YsVitaVboUploads(){return uploaded;}
extern "C" unsigned long long YsVitaVboDraws(){return draws;}
extern "C" unsigned long long YsVitaVboVertices(){return vertices;}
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
        glVertexPointer(3,GL_FLOAT,sizeof(Vertex),(const void*)offsetof(Vertex,p));
        if(b.hasNormal){glEnableClientState(GL_NORMAL_ARRAY);glNormalPointer(GL_FLOAT,sizeof(Vertex),(const void*)offsetof(Vertex,n));}
        else glDisableClientState(GL_NORMAL_ARRAY);
        if(b.hasColor){glEnableClientState(GL_COLOR_ARRAY);glColorPointer(4,GL_FLOAT,sizeof(Vertex),(const void*)offsetof(Vertex,c));}
        else glDisableClientState(GL_COLOR_ARRAY);
        glDrawArrays(b.mode,0,b.nVtx);++draws;
    }
    glDisableClientState(GL_VERTEX_ARRAY);glDisableClientState(GL_NORMAL_ARRAY);glDisableClientState(GL_COLOR_ARRAY);
    glBindBuffer(GL_ARRAY_BUFFER,(GLuint)old);
}
void YsGLBufferManager::ActualBuffer::DrawPrimitiveVtx(GLenum) const{DrawPrimitive();}
void YsGLBufferManager::ActualBuffer::DrawPrimitiveVtxNom(GLenum) const{DrawPrimitive();}
void YsGLBufferManager::ActualBuffer::DrawPrimitiveVtxCol(GLenum) const{DrawPrimitive();}
void YsGLBufferManager::ActualBuffer::DrawPrimitiveVtxNomCol(GLenum) const{DrawPrimitive();}
void YsGLBufferManager::ActualBuffer::DrawPrimitiveVtxColPointSize(GLenum) const{DrawPrimitive();}
