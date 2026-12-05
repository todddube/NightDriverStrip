# Raw 64x32 RGB frames -> small animated GIF with an LED-dot look (needs Pillow).
# usage: MAXMS=3000 COLORS=64 python3 tools/gallery/frames_to_gif.py <framesdir> <out.gif>
import sys, os
from PIL import Image
W, H, S = 64, 32, 3                     # 3 px per LED: 2 px lit, 1 px gap -> 192x96
d, out = sys.argv[1], sys.argv[2]
files = [f for f in sorted(os.listdir(d)) if f.endswith('.rgb') and int(f.split('-')[1].split('.')[0]) < int(os.environ.get('MAXMS', 4000))]
stamps = [int(f.split('-')[1].split('.')[0]) for f in files]
mask = Image.new('L', (W * S, H * S), 0)
for y in range(H):
    for x in range(W):
        mask.paste(255, (x * S, y * S, x * S + S - 1, y * S + S - 1))
frames, durs, last = [], [], None
for i, f in enumerate(files):
    raw = open(os.path.join(d, f), 'rb').read()[:W * H * 3]
    if len(raw) != W * H * 3: continue
    if raw == last and durs: durs[-1] += (stamps[i] - stamps[i - 1]); continue   # merge repeats
    last = raw
    big = Image.frombytes('RGB', (W, H), raw).resize((W * S, H * S), Image.NEAREST)
    canvas = Image.new('RGB', big.size, (12, 12, 14)); canvas.paste(big, mask=mask)
    frames.append(canvas.quantize(colors=int(os.environ.get('COLORS', 128)), method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE))
    nxt = stamps[i + 1] if i + 1 < len(stamps) else stamps[i] + 33
    durs.append(max(nxt - stamps[i], 20))
durs = [max(20, round(v / 10) * 10) for v in durs]
frames[0].save(out, save_all=True, append_images=frames[1:], duration=durs, loop=0, optimize=True, disposal=1)
print(f"{os.path.basename(out)}: {len(frames)} frames, {os.path.getsize(out)//1024} KB")
