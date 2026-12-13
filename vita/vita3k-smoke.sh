#!/usr/bin/env bash
# Internal acceptance; emulator/firmware are isolated and never packaged.
set -Eeuo pipefail
vpk="$(realpath "$1")";report="$(realpath -m "$2")";mkdir -p "$report"
work="$(mktemp -d)"
export HOME="$work/home" XDG_DATA_HOME="$work/data" XDG_CONFIG_HOME="$work/config" XDG_CACHE_HOME="$work/cache"
mkdir -p "$HOME" "$XDG_DATA_HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME"
export LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe SDL_AUDIODRIVER=dummy QT_QPA_PLATFORM=xcb
pid=""
cleanup(){
    if [[ -n "$pid" ]];then kill "$pid" 2>/dev/null||true;wait "$pid" 2>/dev/null||true;fi
    find "$work" -type f -iname 'Vita3K.log' -exec cp {} "$report/" \; || true
    for log in "$report/menu-emulator.log" "$report/flight-emulator.log" "$report/menu-native.log" "$report/flight-native.log"; do
        if [[ -f "$log" ]]; then echo "=== $(basename "$log") ==="; tail -n 60 "$log"; fi
    done
    rm -rf "$work"
}
trap cleanup EXIT
# Use the exact official release asset and check its published digest.
verified=0
for i in 1 2 3;do
    curl -fsSL --retry 2 'https://api.github.com/repos/Vita3K/Vita3K/releases/tags/continuous' -o "$report/emulator-release.json" || continue
    python3 - "$report/emulator-release.json" > "$report/asset.txt" <<'PY'
import json,sys,re
r=json.load(open(sys.argv[1]))
a=next(a for a in r["assets"] if a["name"]=="Vita3K-x86_64.AppImage")
assert re.fullmatch("sha256:[0-9a-f]{64}",a["digest"])
assert a["browser_download_url"]=="https://github.com/Vita3K/Vita3K/releases/download/continuous/Vita3K-x86_64.AppImage"
print(a["digest"][7:]);print(a["browser_download_url"])
PY
    mapfile -t meta < "$report/asset.txt"
    if curl -fL --retry 2 --max-time 180 "${meta[1]}" -o "$work/Vita3K.AppImage" && echo "${meta[0]}  $work/Vita3K.AppImage"|sha256sum -c -;then verified=1;break;fi
done
[[ "$verified" == 1 ]]
chmod +x "$work/Vita3K.AppImage"
cd "$work"
./Vita3K.AppImage --appimage-extract > "$report/extract.log"
emu="$work/squashfs-root/AppRun"
"$emu" --version > "$report/emulator-version.txt"
icd="$(find /usr/share/vulkan/icd.d -name 'lvp_icd*.json' -print -quit)";test -n "$icd"
export VK_DRIVER_FILES="$icd" VK_ICD_FILENAMES="$icd"
firmware(){
    local name="$1" digest="$2";shift 2
    for url in "$@";do
        if curl -fL --retry 1 --max-time 120 "$url" -o "$work/$name" && echo "$digest  $work/$name"|sha256sum -c -;then return 0;fi
    done
    return 1
}
firmware firmware.pup 6ef6dc8da6db026f28647713e473486d770087a605c52a8d751bfca7478386cf \
    'https://dmx01.psv.update.playstation.net/update/psv/image/2022_0209/rel_f2c7b12fe85496ec88a0391b514d6e3b/PSVUPDAT.PUP' \
    'http://dmx01.psv.update.playstation.net/update/psv/image/2022_0209/rel_f2c7b12fe85496ec88a0391b514d6e3b/PSVUPDAT.PUP'
firmware fonts.pup c3c03fc7363dd573d90e5157629bf11551f434b283cc898d9ffc71dd716b791c \
    'http://dus01.psp2.update.playstation.net/update/psp2/image/2022_0209/sd_59dcf059d3328fb67be7e51f8aa33418/PSP2UPDAT.PUP'
timeout 120 "$emu" --firmware "$work/firmware.pup" > "$report/firmware-install.log" 2>&1
timeout 120 "$emu" --firmware "$work/fonts.pup" > "$report/font-install.log" 2>&1
vs="$(find "$work" -type d -name vs0 -print -quit)";test -n "$vs"
vitafs="$(dirname "$vs")"
test -n "$(find "$vitafs/vs0" -type f -print -quit)"
test -n "$(find "$vitafs/sa0" -type f -print -quit)"
native="$vitafs/ux0/data/YSFlightVita";mkdir -p "$native"
# Runtime shader compiler is required by VitaGL. Install only in this isolated emulator.
# Never include it in the game or diagnostic artifacts.
if [[ -n "${VITA_SHADER_COMPILER:-}" ]];then
    mkdir -p "$vitafs/ur0/data";cp "$VITA_SHADER_COMPILER" "$vitafs/ur0/data/libshacccg.suprx"
fi
if [[ ! -s "$vitafs/ur0/data/libshacccg.suprx" && ! -s "$vitafs/ur0/data/external/libshacccg.suprx" ]]; then
    mkdir -p "$vitafs/ur0/data"
    module="$vitafs/ur0/data/libshacccg.suprx"
    curl -fsSL --retry 2 --max-time 90 https://raw.githubusercontent.com/AnimMouse/SceShaccCg/main/libshacccg.suprx -o "$module"
    echo "188adb8c34c3983d63244c32d981fd7b518a8dcfd200f5886233fface6b5fa40  $module" | sha256sum -c -
    test "$(stat -c %s "$module")" -eq 3407920
fi
"$emu" --frontend sdl --backend-renderer Vulkan "$vpk" > "$report/menu-emulator.log" 2>&1 & pid=$!
for i in $(seq 1 240);do
    kill -0 "$pid" 2>/dev/null||break
    if [[ -f "$native/native.log" ]] && [[ "$(grep -c '^MENU_FRAME ' "$native/native.log"||true)" -ge 3 ]];then break;fi
    sleep 1
done
if [[ -f "$native/native.log" ]];then cp "$native/native.log" "$report/menu-native.log";fi
kill -0 "$pid" 2>/dev/null
test "$(grep -c '^MENU_FRAME ' "$native/native.log")" -ge 3
import -window root "$report/menu.png"
kill "$pid" 2>/dev/null||true;wait "$pid" 2>/dev/null||true;pid=""
# Fresh process runs the same installed game through the original YFS loader.
touch "$native/lab-flight";rm -f "$native/native.log"
"$emu" --frontend sdl --backend-renderer Vulkan --installed-path YSFL00001 > "$report/flight-emulator.log" 2>&1 & pid=$!
# A YFS mission starts in CENTERJOYSTICK, not RUNNING. Send actual
# controller/touch input through the emulator, never modify simState or time.
confirmed=0
for i in $(seq 1 90);do
    kill -0 "$pid" 2>/dev/null||break
    if [[ -f "$native/native.log" ]] && grep -q '^FLIGHT_FRAME ' "$native/native.log"; then
        if [[ "$confirmed" == 0 ]]; then
            import -window root "$report/flight-before-input.png"
            echo "Sending touch and Cross keyboard mappings to the original center-joystick dialog"
            confirmed=1
        fi
        if python3 - "$native/native.log" <<'PY'
import re,sys
frames=[(int(f),float(t)) for f,t in re.findall(r"^FLIGHT_FRAME frames=(\d+) time=(\S+)",open(sys.argv[1]).read(),re.M)]
running=[(f,t) for f,t in frames if t>0]
sys.exit(not(len(running)>=3 and running[-1][1]-running[0][1]>=2.0))
PY
        then break;fi
        # Retry only while the simulation time is still zero. Center click
        # is mapped to Vita front touch; default Cross is X or K by version.
        if ! grep -Eq '^FLIGHT_FRAME .*time=([1-9][0-9]*\.|0\.[0-9]*[1-9])' "$native/native.log";then
            xdotool mousemove 640 400 mousedown 1; sleep 0.25; xdotool mouseup 1
            xdotool keydown x; sleep 0.25; xdotool keyup x
            xdotool keydown k; sleep 0.25; xdotool keyup k
        fi
    fi
    sleep 1
done
if [[ -f "$native/native.log" ]];then cp "$native/native.log" "$report/flight-native.log";fi
import -window root "$report/flight.png" || true
kill -0 "$pid" 2>/dev/null
python3 - "$report/flight-native.log" <<'PY'
import re,sys
frames=[(int(f),float(t),float(x),float(y),float(z)) for f,t,x,y,z in re.findall(r"^FLIGHT_FRAME frames=(\d+) time=(\S+) x=(\S+) y=(\S+) z=(\S+)",open(sys.argv[1]).read(),re.M)]
running=[f for f in frames if f[1]>0]
assert len(running)>=3, "Original mission never reached active simulation after input"
assert running[-1][0]>running[0][0] and running[-1][1]-running[0][1]>=2.0, running
vbo=[tuple(map(int,x)) for x in re.findall(r"^VBO_FRAME uploads=(\d+) draws=(\d+) vertices=(\d+)",open(sys.argv[1]).read(),re.M)]
assert vbo and vbo[-1][0]>0 and vbo[-1][1]>0 and vbo[-1][2]>0, "No original geometry uploaded/drawn"
assert len(vbo)>1 and vbo[-1][1]>vbo[0][1], "No continuing geometry draws"
print("VITA3K PASS original mission frames and simulation time advance",running[0],running[-1],vbo[-1])
PY
# A passing boot/flight smoke is not full stability or control validation.
