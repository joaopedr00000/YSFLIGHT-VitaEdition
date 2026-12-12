#!/usr/bin/env python3
"""Inventory desktop GL calls vs pinned vitaGL header; heuristic, not a link test."""
import pathlib, re, json, sys
root=pathlib.Path(sys.argv[1])
header=pathlib.Path(sys.argv[2]).read_text(errors="replace")
out=pathlib.Path(sys.argv[3])
patterns=re.compile(r"\b(gl(?:u)?[A-Z][A-Za-z0-9_]*)\s*\(")
def scan(paths):
    found={}
    for p in paths:
        if p.suffix not in (".c",".cpp",".h"): continue
        s=p.read_text(errors="replace")
        s=re.sub(r"/\*.*?\*/|//[^\n]*","",s,flags=re.S)
        for name in set(patterns.findall(s)):
            found.setdefault(name,[]).append(str(p.relative_to(root)))
    return found
game=scan((root/"src").rglob("*"))
public=scan((root/"public"/"src").rglob("*"))
declared=set(patterns.findall(header))
missing=lambda calls:{n:sorted(p) for n,p in sorted(calls.items()) if n not in declared}
report={"method":"Text scan; includes inactive paths, not proof of availability or execution",
        "game_missing":missing(game),"public_missing":missing(public),
        "game_total":len(game),"public_total":len(public)}
out.write_text(json.dumps(report,indent=2))
print("Game GL calls:",len(game),"not declared:",len(report["game_missing"]))
print("Public GL calls:",len(public),"not declared:",len(report["public_missing"]))
print("Game missing:",", ".join(report["game_missing"]))
