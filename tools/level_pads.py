"""Set each pad's level in lt_sound.h from tests/sound_audit's loudness (the loudest 50 ms), toward a target per role.
   python3 tools/level_pads.py build/host/audit.txt"""
import re, sys
TARGET = {0: 6500, 1: 6000, 2: 3600, 3: 2600, 4: 1400, 5: 1200, 6: 3200, 7: 2000}
SPARSE = {"CRICKETS", "CLOCK", "TIMER TICK", "WIND-UP", "MICROWAVE", "SATELLITE", "CUCKOO", "GULL", "SONGBIRD", "VINYL"}
src = open("firmware/src/lt_sound.h").read()
meas = {}
for ln in open(sys.argv[1]):
    k, p, lvl, pk, rms = ln.split()
    meas[(int(k), int(p))] = (int(lvl), float(pk), float(rms))
start = src.index("static const kit_t KITS[]")
end = src.index("#define N_KIT")
block = src[start:end]
kits = block.split('\n    {"')[1:]
out = block.split('\n    {"')[0]
for ki, kb in enumerate(kits):
    lines = kb.split("\n")
    pi = 0
    for li, l in enumerate(lines):
        m = re.match(r'(\s+\{?\s*)(DRUM|MODAL|PLUCK|NOISE|PART|PAD)\("([^"]+)"(.*), (\d+), (-?\d+)\)(\}?\}?,?)$', l)
        if not m:
            continue
        name = m.group(3)
        lvl, pk, rms = meas[(ki, pi)]
        tgt = TARGET.get(pi, 3500)
        if name in SPARSE: tgt = 1300
        if pi >= 8 and m.group(2) == "PAD": tgt = 4200
        new = lvl * tgt / max(rms, 1.0)
        if pk * new / lvl > 26000: new = lvl * 26000 / pk          # (no hit past -2 dB)
        new = int(max(20, min(255, round(new))))
        lines[li] = f'{m.group(1)}{m.group(2)}("{name}"{m.group(4)}, {new}, {m.group(6)}){m.group(7)}'
        print(f"{ki} {pi:2d} {name:14s} {lvl:3d} -> {new:3d}  (rms {rms:6.0f}, peak {pk:6.0f})")
        pi += 1
    out += '\n    {"' + "\n".join(lines)
src = src[:start] + out + src[end:]
open("firmware/src/lt_sound.h", "w").write(src)
