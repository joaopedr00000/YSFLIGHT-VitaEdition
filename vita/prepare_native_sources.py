#!/usr/bin/env python3
"""Apply narrow, checked VitaSDK adaptations to the pinned upstream sources."""
from pathlib import Path
def patch(path,changes):
    p=Path(path)
    c=p.read_text()
    for a,b in changes:
        if c.count(a)!=1:
            raise RuntimeError(f"{p}: expected exactly one occurrence of {a!r}")
        c=c.replace(a,b,1)
    p.write_text(c)
    print("VITA source compatibility:",p)
# Vita newlib's dirent has a filename but no Unix inode number. Use the
# existing filename filters and validate stat() rather than reading garbage.
# Close directory handles on the successful enumeration path.
patch("public/src/fsguilib/filedialog/fsguifiledialog_linux.cpp",[
    ("if(dr->d_ino!=0 && dr->d_name[0]!='.')","if(dr->d_name[0]!='.')"),
    ("stat(fn,&st);","if(0!=stat(fn,&st)) continue;"),
    ("if(0==strcmp(filename.Txt()+filename.Strlen()-ext[extIdx].Strlen(),ext[extIdx]))","if(filename.Strlen()>=ext[extIdx].Strlen() && 0==strcmp(filename.Txt()+filename.Strlen()-ext[extIdx].Strlen(),ext[extIdx]))"),
    ("\n\treturn YSOK;\n}\n// Getting file list <<","\n\tclosedir(dp);\n\treturn YSOK;\n}\n// Getting file list <<"),
])
patch("public/src/ysport/src/linux/ysunixfileinfo.cpp",[
    ('if(0!=de->d_ino && 0!=strcmp(de->d_name,".") && 0!=strcmp(de->d_name,".."))','if(0!=strcmp(de->d_name,".") && 0!=strcmp(de->d_name,".."))'),
    ("stat(ful,&st);","if(0!=stat(ful,&st)) continue;"),
    ("\n\treturn YSOK;\n}","\n\tclosedir(dp);\n\treturn YSOK;\n}"),
])
# Desktop depth-only FBOs are not available through the VitaGL GL1 backend.
# Return an explicit error to the caller rather than fabricate a working FBO.
p=Path("public/src/ystexturemanager/src/gl/ystexturemanager_gl.cpp")
c=p.read_text()
a=c.index("/* static */ YSRESULT YsTextureManager::CreateDepthMapRenderTarget(")
b=c.index("/* static */ YSBOOL YsTextureManager::IsTextureReady(",a)
original=c[a:b]
assert "glDrawBuffer(GL_NONE);" in original
p.write_text(c[:a]+"""/* static */ YSRESULT YsTextureManager::CreateDepthMapRenderTarget(ActualTexture *texPtr,int wid,int hei)
{
    (void)texPtr; (void)wid; (void)hei;
    printf("Vita GL1: depth-only render targets unavailable\\n");
    return YSERR;
}

"""+c[b:])
print("VITA source compatibility:",p)

# Replace only the pinned GL1 buffer backend, not the desktop target or engine.
patch("public/src/ysglcpp/src/gl1/ysglbuffermanager_gl1.h",[(
    "GLuint listIdent;",
    "GLuint listIdent;\n        GLsizei nVtx=0;\n        GLenum mode=GL_POINTS;\n        bool hasNormal=false,hasColor=false;\n        GLsizei stride=0;\n        unsigned normalOffset=0,colorOffset=0;"
)])
p=Path("public/src/ysglcpp/src/gl1/ysglbuffermanager_gl1.cpp")
assert "glNewList(buf.listIdent,GL_COMPILE)" in p.read_text()
p.write_text(Path("vita/ysglbuffermanager_vita.cpp").read_text())
print("VITA VBO backend:",p)

# Persistent work-sharing native pool; host/original builds retain upstream.
p=Path("public/src/ysclass11/src/ysthreadpool.cpp")
assert "preventRecursiveUse.try_lock()" in p.read_text()
p.write_text(Path("vita/ysthreadpool_vita.cpp").read_text())
print("VITA persistent worker pool:",p)
