#!/usr/bin/env python3
"""Cross-compile real YSFLIGHT engine TUs with original CMake include graph.
An object-only gate; no emulator or link claim. Preserve failures for porting.
"""
import concurrent.futures, json, os, pathlib, shlex, subprocess, sys
root=pathlib.Path.cwd()
db=pathlib.Path(sys.argv[1])
out=pathlib.Path(sys.argv[2]).resolve(); out.mkdir(parents=True,exist_ok=True)
gl=pathlib.Path(sys.argv[3]).resolve()
entries=json.loads(db.read_text())
chosen={}
modules={"common","config","filename","dynamics","autopilot","pathplanning","externalconsole","util","vehicle","scenery","core","ui","gui","main","graphics"}
for e in entries:
    p=pathlib.Path(e["file"]).resolve()
    try: rel=p.relative_to(root)
    except ValueError: continue
    if len(rel.parts)<3 or rel.parts[0]!="src": continue
    mod=rel.parts[1]
    if mod=="platform" and rel.as_posix()=="src/platform/linux/fsglx.cpp":
        chosen["src/platform/vita/fsplatform.cpp"]=e
    elif mod in modules and p.suffix in (".cpp",".c",".cc") and not any(x in rel.parts for x in ("gl2.0","d3d9","null","nownd")):
        if mod=="main" and p.name!="fsmain.cpp": continue
        # Some sources are shared by multiple renderer targets; select GL1 flags.
        key=rel.as_posix()
        if key not in chosen or "_gl1.dir" in e.get("command",""):
            chosen[key]=e
assert "src/main/fsmain.cpp" in chosen and "src/platform/vita/fsplatform.cpp" in chosen
assert len(chosen)>50, len(chosen)
def compile_one(item):
    rel,e=item
    args=e.get("arguments") or shlex.split(e["command"])
    flags=[]; i=1
    while i<len(args):
        a=args[i]
        if a in ("-I","-isystem","-D","-U"):
            flags.extend([a,args[i+1]]); i+=2; continue
        if a.startswith(("-I","-D","-U")): flags.append(a)
        i+=1
    src=root/rel
    dest=out/(rel.replace("/","__")+".o")
    compiler="arm-vita-eabi-gcc" if src.suffix==".c" else "arm-vita-eabi-g++"
    cmd=[compiler,"-O1","-g0","-std=gnu11" if src.suffix==".c" else "-std=gnu++17","-I"+str(gl),*flags,"-c",str(src),"-o",str(dest)]
    p=subprocess.run(cmd,cwd=e["directory"],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,errors="replace")
    (out/(dest.name+".log")).write_text(shlex.join(cmd)+"\n"+p.stdout)
    return {"source":rel,"returncode":p.returncode,"diagnostic":p.stdout[-2500:]}
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
    results=list(pool.map(compile_one,sorted(chosen.items())))
(out/"arm-object-report.json").write_text(json.dumps(results,indent=2))
failed=[r for r in results if r["returncode"]]
print("REAL YSFLIGHT ARM OBJECTS:",len(results)-len(failed),"/",len(results))
for r in failed: print(r["source"],r["diagnostic"][-900:])
sys.exit(bool(failed))
