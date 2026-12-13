import math
FS=44100
def fmt(name, ctype, vals, per=12):
    s=f"static const {ctype} {name}[{len(vals)}] = {{\n"
    for i in range(0,len(vals),per):
        s+="    "+", ".join(str(v) for v in vals[i:i+per])+",\n"
    return s+"};\n"
out=""
# DJ filter: 0..63 low-pass 150 Hz..7 kHz, 65..127 high-pass 30 Hz..3 kHz (64: off)
tone=[]
for k in range(128):
    if k<64: fc=150*(7000/150)**(k/63)
    elif k==64: fc=0
    else: fc=30*(3000/30)**((k-65)/62)
    tone.append(int(round(2*math.sin(math.pi*fc/FS)*32768)) if fc else 0)
out+=fmt("TONE_F","uint16_t",tone)
# Karplus-Strong periods, MIDI 12..23, Q8 samples
per=[int(round(FS/(440*2**((n-69)/12))*256)) for n in range(12,24)]
out+=fmt("PER_Q8","uint32_t",per,6)
# ring: 96 directions from the top, clockwise, Q12
rc=[int(round(4096*math.cos(math.radians(-90+j*3.75)))) for j in range(96)]
rs=[int(round(4096*math.sin(math.radians(-90+j*3.75)))) for j in range(96)]
out+=fmt("RING_C","int16_t",rc,16)+fmt("RING_S","int16_t",rs,16)
# mu-law
def ulaw_dec(b):
    b=~b&0xFF
    sign=b&0x80; e=(b>>4)&7; m=b&15
    x=((m<<3)+0x84)<<e
    x-=0x84
    return -x if sign else x
dec=[ulaw_dec(b) for b in range(256)]
out+=fmt("ULAW","int16_t",dec,16)
exp=[0]*256
for i in range(256):
    e=0
    v=i
    while v>1: v>>=1; e+=1
    exp[i]=e if i else 0
out+=fmt("ULAW_EXP","uint8_t",exp,32)
open("tables.h","w").write(out)
print(out[:600]); print(len(out))
# check roundtrip
def enc(x):
    sign=0
    if x<0: x=-x; sign=0x80
    if x>32635: x=32635
    x+=0x84
    e=exp[(x>>7)&0xFF]
    m=(x>>(e+3))&15
    return (~(sign|(e<<4)|m))&0xFF
err=max(abs(dec[enc(x)]-x) for x in range(-32768,32768,7))
print("max roundtrip err", err, "dec range", min(dec), max(dec))
# Hann window, 257 points (the last for interpolation), Q15
hann=[int(round(32767*0.5*(1-math.cos(2*math.pi*i/256)))) for i in range(257)]
extra=fmt("HANN","int16_t",hann,16)
# 1/n, Q15, n = 0..32 (0 -> 0)
rec=[0]+[int(32768//n) if n>1 else 32767 for n in range(1,33)]
extra+=fmt("RECIP","uint16_t",rec,11)
open("tables.h","a").write(extra)
# sqrt(i / 256) x 256, i = 0..256: an ellipse's half width
sq=[int(round(math.sqrt(i/256)*256)) for i in range(257)]
open("tables.h","a").write(fmt("SQRT_Q8","uint16_t",sq,16))
