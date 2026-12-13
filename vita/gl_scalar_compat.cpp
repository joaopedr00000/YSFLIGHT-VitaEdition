// Independent fixed-function scalar adapters for desktop GL1 calls.
// Rasterization, selection, texture generation and GLU tessellation are NOT covered.
#include <vitaGL.h>
#include <limits>
#include <algorithm>
extern "C" {
void glColor3d(GLdouble r,GLdouble g,GLdouble b){glColor3f((GLfloat)r,(GLfloat)g,(GLfloat)b);}
void glColor4d(GLdouble r,GLdouble g,GLdouble b,GLdouble a){glColor4f((GLfloat)r,(GLfloat)g,(GLfloat)b,(GLfloat)a);}
static GLfloat signedColor(GLint x){
    return (GLfloat)std::max(-1.0, (double)x/(double)std::numeric_limits<GLint>::max());
}
void glColor3i(GLint r,GLint g,GLint b){glColor3f(signedColor(r),signedColor(g),signedColor(b));}
void glNormal3d(GLdouble x,GLdouble y,GLdouble z){glNormal3f((GLfloat)x,(GLfloat)y,(GLfloat)z);}
void glNormal3dv(const GLdouble *v){glNormal3d(v[0],v[1],v[2]);}
void glTexCoord2d(GLdouble s,GLdouble t){glTexCoord2f((GLfloat)s,(GLfloat)t);}
void glTexCoord2dv(const GLdouble *v){glTexCoord2d(v[0],v[1]);}
}
