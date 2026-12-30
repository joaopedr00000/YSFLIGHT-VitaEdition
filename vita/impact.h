#pragma once

namespace VitaImpact {
// Emit the same triangles and normals as FsExplosion::PrepareFireballVertexArray.
// Outward triangles use the reverse order of the source table.
template <class Emit>
void Fireball(const float *mesh,bool half,bool inside,Emit emit)
{
    for(int i=0; i<32; ++i){
        const auto tri=mesh+9*i;
        if(half && (tri[1]<0 || tri[4]<0 || tri[7]<0))continue;
        for(int j=0; j<3; ++j){
            const auto p=tri+3*(inside ? j : 2-j);
            emit(p[0],p[1],p[2],p[0],p[1],p[2]);
        }
    }
}

// Two independent triangle strips, each closed by sample 16.
template <class Emit>
void PlumeSide(const float *circle,bool reverse,Emit emit)
{
    for(int i=0; i<=16; ++i){
        const auto p=circle+3*i;
        for(int j=0; j<2; ++j){
            emit(p[0],(bool(j)!=reverse ? p[1] : 0.f),p[2],p[0],0.f,p[2]);
        }
    }
}

enum Effect : unsigned { Tracer=1, Flash=2, Fire=4, Water=8, Particles=16 };
void Mark(Effect effect);
bool UseImmediate();
}
