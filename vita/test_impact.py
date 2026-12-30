"""Run the Vita effect emitter against the original YSFLIGHT mesh data."""
from pathlib import Path
import subprocess
import tempfile

vita = Path(__file__).resolve().parent
source = (vita.parent / "src/core/fsexplosion.cpp").read_text()
tables = source[source.index("const float FsExplosion::FireBallVtx["):
                source.index("/* static */ void FsExplosion::PrepareFireballVertexArray")]
test = r'''
#include "impact.h"
#include <cassert>
#include <cmath>
struct FsExplosion { static const float FireBallVtx[], Circle[]; };
''' + tables + r'''
int main(){
    auto mesh=FsExplosion::FireBallVtx;
    for(int half=0;half<2;half++){
        for(int inside=0;inside<2;inside++){
            int count=0;
            VitaImpact::Fireball(mesh,half,inside,[&](float x,float y,float z,float nx,float ny,float nz){
                assert(x==nx && y==ny && z==nz);
                assert(!half || y>=0);
                assert(std::abs(x*x+y*y+z*z-1)<0.00001f);
                // The first 16 triangles of the original model form its upper half.
                int corner=inside ? count%3 : 2-count%3;
                const float *p=mesh+9*(count/3)+3*corner;
                assert(x==p[0] && y==p[1] && z==p[2]);
                ++count;
            });
            assert(count==(half ? 48 : 96));
        }
    }
    for(int side=0;side<2;side++){
        int count=0;
        VitaImpact::PlumeSide(FsExplosion::Circle,side,[&](float x,float y,float z,float nx,float ny,float nz){
            const float *p=FsExplosion::Circle+3*(count/2);
            assert(x==p[0] && z==p[2] && nx==x && ny==0 && nz==z);
            assert(y==((count%2==side) ? 0.f : p[1]));
            ++count;
        });
        assert(count==34);
    }
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "test"
    subprocess.run(["g++", "-std=c++17", "-fsanitize=address,undefined", "-I", vita,
                    "-x", "c++", "-", "-o", exe], input=test, text=True, check=True)
    subprocess.run([exe], check=True)
print("PASS: full/half fireball, both windings and both plume strips")
