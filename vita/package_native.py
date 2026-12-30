#!/usr/bin/env python3
"""Package the original native ELF and original runtime, never a probe."""
import pathlib,sys,zipfile,hashlib,struct
root=pathlib.Path.cwd()
build=pathlib.Path(sys.argv[1])
dist=pathlib.Path(sys.argv[2]);dist.mkdir(parents=True,exist_ok=True)
font=pathlib.Path("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")
assert (build/"eboot.bin").stat().st_size>100000
assert (root/"runtime/misc/aim9.srf").is_file()
assert (root/"runtime/mission/Honolulu-Scenic.yfs").is_file()
title="YSFlight Vita"
vpk=dist/(title+".vpk")
# Keep the install name and identity consistent across SDK-generated templates.
def package_sfo(template):
    data=bytearray(template)
    magic,version,keys,values,count=struct.unpack_from("<4s4I",data)
    assert magic==b"\0PSF" and version==0x101
    fields={"TITLE":title,"STITLE":title,"TITLE_ID":"YSFL00034","APP_VER":"00.34"}
    for index in range(count):
        entry=20+16*index
        key,fmt,_,capacity,offset=struct.unpack_from("<HHIII",data,entry)
        name=data[keys+key:values].split(b"\0",1)[0].decode("ascii")
        if name in fields:
            value=fields.pop(name).encode("utf-8")+b"\0"
            assert fmt==0x204 and len(value)<=capacity and values+offset+capacity<=len(data)
            struct.pack_into("<I",data,entry+4,len(value))
            data[values+offset:values+offset+capacity]=value.ljust(capacity,b"\0")
    assert not fields
    return bytes(data)
with zipfile.ZipFile(vpk,"w",zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    z.write(build/"eboot.bin","eboot.bin")
    z.writestr("sce_sys/param.sfo",package_sfo((build/"param.sfo").read_bytes()))
    for p in sorted((root/"runtime").rglob("*")):
        if p.is_file():
            rel=p.relative_to(root/"runtime")
            if p.suffix.lower() in (".dll",".so",".dylib",".exe") or rel.parts[0]=="bundle":continue
            z.write(p,str(rel))
    z.write(font,"fonts/DejaVuSans.ttf")
    z.write("/usr/share/doc/fonts-dejavu-core/copyright","fonts/LICENSE-DejaVu.txt")
    z.write(root/"LICENSE","LICENSE-YSFLIGHT.txt")
    for p in sorted((root/"glu-9.0.3").glob("*")):
        if p.is_file() and p.name.lower().startswith(("license","copying")):z.write(p,"licenses/mesa-"+p.name)
    for p in sorted((root/"public").glob("*")):
        if p.is_file() and p.name.lower().startswith(("license","copying")):z.write(p,"licenses/captainys-"+p.name)
    z.write(root/"vita/README.md","PORT-STATUS.txt")
with zipfile.ZipFile(vpk) as z:
    assert z.testzip() is None
    names=set(z.namelist())
    assert {"eboot.bin","sce_sys/param.sfo","misc/aim9.srf","mission/Honolulu-Scenic.yfs","fonts/DejaVuSans.ttf"}<=names
    assert any(n.startswith("aircraft/") for n in names) and any(n.startswith("scenery/") for n in names)
    assert not any(n.lower().endswith((".suprx",".pup")) for n in names)
    print("PACKAGE PASS original runtime files",len(names),"bytes",vpk.stat().st_size)
(vpk.with_suffix(".vpk.sha256")).write_text(hashlib.sha256(vpk.read_bytes()).hexdigest()+"  "+vpk.name+"\n")
