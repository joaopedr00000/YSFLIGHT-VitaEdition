#!/usr/bin/env python3
"""Build the ORIGINAL GL1 executable from CMake's actual object/archive graph.
Desktop libraries are never linked into the native executable. Unsupported
functions fail compilation/linking rather than being fabricated.
"""
import concurrent.futures, hashlib, json, os, pathlib, shlex, subprocess, sys
root=pathlib.Path.cwd().resolve()
host=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]).resolve()
glu=pathlib.Path(sys.argv[3]).resolve()
gl=pathlib.Path(sys.argv[4]).resolve()
out.mkdir(parents=True,exist_ok=True)
sdk=pathlib.Path(os.environ["VITASDK"])/"arm-vita-eabi"
def run(cmd,log,cwd=root):
    p=subprocess.run([str(x) for x in cmd],cwd=cwd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,errors="replace")
    log.write_text(shlex.join([str(x) for x in cmd])+"\n"+p.stdout)
    return p.returncode
def resolve(cwd,p):return (cwd/p).resolve()
db={}
for e in json.loads((host/"compile_commands.json").read_text()):
    args=e.get("arguments") or shlex.split(e["command"])
    if "-o" not in args:continue
    obj=resolve(pathlib.Path(e["directory"]),args[args.index("-o")+1])
    db[obj]=(e,args)
# CMake Makefiles describe each static archive's members explicitly.
archive_map={}
for f in host.rglob("link.txt"):
    cwd=f.parent.parent.parent
    for line in f.read_text().splitlines():
        args=shlex.split(line)
        if not args or pathlib.Path(args[0]).name not in ("ar","gcc-ar","llvm-ar"):continue
        libs=[resolve(cwd,a) for a in args[1:] if a.endswith(".a")]
        objs=[resolve(cwd,a) for a in args[1:] if a.endswith((".o",".obj"))]
        if libs and objs:archive_map[libs[0]]=objs
main=host/"main/CMakeFiles/ysflight64_gl1.dir/link.txt"
cwd=main.parent.parent.parent
linkargs=shlex.split(main.read_text())
mainobjs=[resolve(cwd,a) for a in linkargs if a.endswith((".o",".obj"))]
libs=list(dict.fromkeys(resolve(cwd,a) for a in linkargs if a.endswith(".a") and resolve(cwd,a).is_relative_to(host)))
assert mainobjs and len(libs)>10, (mainobjs,libs)
assert all(lib in archive_map for lib in libs), [str(x) for x in libs if x not in archive_map]
# Native backend substitutions. The original Android sound backend is silent
# and used only for this offline bootstrap; sound must be implemented later.
mapping={
"src/platform/linux/fsglx.cpp":"src/platform/vita/fsplatform.cpp",
"src/platform/linux/fsairsound.cpp":"src/platform/android/fsairsound.cpp",
"src/ysjoystick/src/linux/ysjoyreader.cpp":"src/ysjoystick/src/vita/ysjoyreader.cpp",
"public/src/fssimplewindow/src/glx/fsglxwrapper.cpp":"vita/fssimplewindow_vita.cpp",
"public/src/fssimplewindow/src/glx/fsglxkeymap.cpp":None,
"public/src/fsguilib/src/linux/fsguiclipboard.cpp":"vita/ys_clipboard.cpp",
"public/src/yssystemfont/src/linux/ysunixsystemfont.cpp":"vita/ys_system_font.cpp",
"public/src/ysport/src/linux/ysunixspecialpath.cpp":"vita/ys_special_path.cpp",
"public/src/ysport/src/linux/ysopenurl.cpp":"vita/ys_open_url.cpp",
"public/src/yssimplesound/src/linux_alsa/yssimplesound_linux_alsa.cpp":"public/src/yssimplesound/src/nownd/yssimplesound_nownd.cpp",
}
flags_common=[os.getenv("YSFLIGHT_OPT","-O1"),"-g0","-fno-delete-null-pointer-checks","-ffunction-sections","-fdata-sections","-DYSFLIGHT_VITA_NATIVE=1","-I"+str(gl),"-I"+str(glu/"include"),"-I"+str(sdk/"include/freetype2"),"-I"+str(root/"vita")]
todo={}
def plan(obj):
    assert obj in db, str(obj)
    e,args=db[obj]
    src=pathlib.Path(e["file"]).resolve()
    rel=src.relative_to(root).as_posix()
    replacement=mapping.get(rel,rel)
    if replacement is None:return None
    p=root/replacement
    assert p.is_file(),str(p)
    flags=[];i=1
    while i<len(args):
        a=args[i]
        if a in ("-I","-isystem","-D","-U"):
            val=args[i+1];i+=2
            if a in ("-I","-isystem") and val.startswith("/usr/"):continue
            flags.extend([a,val]);continue
        if a.startswith(("-I","-D","-U")) and not a.startswith("-I/usr/"):flags.append(a)
        i+=1
    dest=out/(hashlib.sha256(str(obj.relative_to(host)).encode()).hexdigest()[:16]+"-"+p.stem+".o")
    # VitaGL's header is used by its backend directly; engine sources use the
    # desktop GL declarations because those calls are resolved at native link.
    todo[dest]=(p,flags,pathlib.Path(e["directory"]))
    return dest
mainnative=[x for obj in mainobjs if (x:=plan(obj)) is not None]
archives={}
for lib in libs:
    members=[x for obj in archive_map[lib] if (x:=plan(obj)) is not None]
    assert members, str(lib)
    dst=out/(hashlib.sha256(str(lib.relative_to(host)).encode()).hexdigest()[:10]+"-"+lib.name)
    archives[dst]=members
extra=[]
for p in [root/"vita/gl_scalar_compat.cpp",root/"vita/gl_raster_compat.cpp"]+sorted(p for p in (glu/"src/libtess").glob("*.c") if p.name!="priorityq-heap.c"):
    obj=out/("extra-"+p.stem+".o")
    todo[obj]=(p,["-I"+str(glu/"src/include"),"-I"+str(glu/"src/libtess")],root)
    extra.append(obj)
assert len(extra)>5,"GLU tessellator sources missing"
assert len(todo)>150,len(todo)
(out/"source-graph.json").write_text(json.dumps({"sources":[str(v[0].relative_to(root)) for v in todo.values()],"archives":[x.name for x in archives]},indent=2))
def compile_one(item):
    dest,(p,flags,cwd)=item
    cpp=p.suffix!=".c"
    cmd=["arm-vita-eabi-g++" if cpp else "arm-vita-eabi-gcc","-std=gnu++17" if cpp else "-std=gnu11",*flags_common,*flags,"-c",p,"-o",dest]
    log=out/(dest.name+".log")
    if os.environ.get("YSFLIGHT_CCACHE")=="1":cmd.insert(0,"ccache")
    rc=run(cmd,log,cwd)
    return {"source":str(p.relative_to(root)),"status":rc,"log":log.name}
with concurrent.futures.ThreadPoolExecutor(max_workers=min(8,os.cpu_count() or 4)) as pool:
    results=list(pool.map(compile_one,todo.items()))
(out/"full-native-results.json").write_text(json.dumps(results,indent=2))
bad=[x for x in results if x["status"]]
print("FULL ORIGINAL TARGET ARM OBJECTS:",len(results)-len(bad),"/",len(results),flush=True)
for x in bad:print(x["source"],(out/x["log"]).read_text()[-1500:],flush=True)
if bad:sys.exit(1)
for lib,objs in archives.items():
    if run(["arm-vita-eabi-ar","rcs",lib,*objs],out/(lib.name+".log")):sys.exit(1)
elf=out/"ysflight32_gl1.elf"
# Static archive group preserves the original graph and resolves its cycles.
cmd=["arm-vita-eabi-g++","-Wl,-q",*[ "-Wl,--wrap="+s for s in ("glGetIntegerv","glPixelStorei","glGenLists","glNewList","glEndList","glDeleteLists","glListBase","glCallList","glCallLists")],"-Wl,--gc-sections","-Wl,--defsym=__sce_headroom=0x4000","-Wl,-Map="+str(out/"native.map"),"-o",elf,*mainnative,*extra,"-Wl,--start-group",*archives,
    "-lvitaGL","-lvitashark","-lSceShaccCgExt","-lmathneon","-lfreetype","-lpng","-ljpeg","-lbz2","-lz","-Wl,--whole-archive","-lpthread","-Wl,--no-whole-archive","-lm","-Wl,--end-group",
    "-lSceAppMgr_stub","-lSceAppUtil_stub","-lSceCtrl_stub","-lSceCommonDialog_stub","-lSceDisplay_stub","-lSceGxm_stub","-lSceShaccCg_stub","-lSceSysmodule_stub","-lSceSysmem_stub","-lScePower_stub","-lSceTouch_stub","-lSceRtc_stub","-lSceNet_stub","-lSceNetCtl_stub","-lSceIofilemgr_stub","-lSceLibKernel_stub","-lSceKernelDmacMgr_stub","-ltaihen_stub"]
if run(cmd,out/"native-link.log"):
    print((out/"native-link.log").read_text()[-16000:]);sys.exit(1)
if run(["arm-vita-eabi-readelf","-h",elf],out/"native-elf.txt"):sys.exit(1)
assert "ARM" in (out/"native-elf.txt").read_text()
if run(["arm-vita-eabi-nm","--defined-only",elf],out/"native-symbols.log"):sys.exit(1)
symbols={line.split()[-1] for line in (out/"native-symbols.log").read_text().splitlines() if line.split()}
required={"pthread_create","pthread_join","pthread_cancel","pthread_once","_newlib_heap_size_user"}
assert required<=symbols, f"missing native pthread symbols: {required-symbols}"
print("NATIVE PTHREAD LINK PASS",sorted(required),flush=True)
print("FULL ORIGINAL NATIVE ELF LINK PASS",flush=True)
