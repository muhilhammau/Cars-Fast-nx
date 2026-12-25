# logstats.py -- frame timing and log size of the port's debug.log runs.
import re, statistics, sys, os

def stats(f):
    if not os.path.exists(f):
        return None
    t = open(f, encoding='utf-8', errors='replace').read()
    ms = [int(x) for x in re.findall(r'\[frame\] frame \d+ took (\d+) ms', t)]
    pairs = re.findall(r'\[fps\] (\d+) frames in (\d+) ms', t)
    fps = [int(a) / (int(b) / 1000.0) for a, b in pairs if int(b)]
    tail = ms[len(ms) // 2:] or [0]
    return dict(bytes=len(t), frames=len(ms), med=statistics.median(ms) if ms else 0,
                tail_med=statistics.median(tail), fps_lines=len(fps),
                fps_med=statistics.median(fps) if fps else 0, fps_max=max(fps) if fps else 0,
                lines=t.count('\n'))

for f in sys.argv[1:]:
    s = stats(f)
    if not s:
        print(f'{f}: missing')
        continue
    print(f"{f:22} bytes={s['bytes']:7d} lines={s['lines']:6d} frames={s['frames']:4d} "
          f"med_ms={s['med']:6.1f} tail_med_ms={s['tail_med']:6.1f} "
          f"fps_lines={s['fps_lines']:3d} fps_med={s['fps_med']:5.1f} fps_max={s['fps_max']:5.1f}")
