#!/usr/bin/env python3
"""Turn a simulator scene capture into vertical videos: clean, stylus-dot and silent."""
import os
import subprocess
import sys

import numpy as np

SIM = "/tmp/sim"
W, H, SCALE = 256, 388, 4
OUT_W, OUT_H = 1080, 1920
FPS = 1000 / 16.715
BG = (17, 19, 21)


def main():
    name, outdir = sys.argv[1], sys.argv[2]
    start, stop, rate = map(int, open(f"{SIM}/video.txt").read().split())
    raw = np.fromfile(f"{SIM}/video.rgb", dtype=np.uint8)
    n = raw.size // (W * H * 3)
    frames = raw[: n * W * H * 3].reshape(n, H, W, 3)
    touch = {}
    for line in open(f"{SIM}/touch.txt"):
        f, on, x, y = map(int, line.split())
        touch[f] = (on, x, y)
    first = min(touch)
    ox, oy = (OUT_W - W * SCALE) // 2, (OUT_H - H * SCALE) // 2
    r = 11
    yy, xx = np.mgrid[-r : r + 1, -r : r + 1]
    d = np.sqrt(xx * xx + yy * yy)
    ring = (d <= r) & (d >= r - 3)
    fill = d < r - 3

    def encode(path, dot, audio):
        cmd = ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{OUT_W}x{OUT_H}", "-r", f"{FPS:.4f}", "-i", "-"]
        if audio:
            cmd += ["-ss", f"{start / FPS:.4f}", "-t", f"{n / FPS:.4f}", "-i", f"{SIM}/output.wav", "-c:a", "aac", "-b:a", "192k"]
        cmd += ["-c:v", "libx264", "-preset", "veryfast", "-crf", "16", "-tune", "animation", "-pix_fmt", "yuv420p", "-r", "60",
                "-movflags", "+faststart", "-shortest" if audio else "-an", path]
        p = subprocess.Popen(cmd, stdin=subprocess.PIPE)
        canvas = np.empty((OUT_H, OUT_W, 3), dtype=np.uint8)
        for i in range(n):
            canvas[:] = BG
            big = frames[i].repeat(SCALE, 0).repeat(SCALE, 1)
            canvas[oy : oy + H * SCALE, ox : ox + W * SCALE] = big
            if dot:
                on, tx, ty = touch.get(first + i, (0, 0, 0))
                if on:
                    cx, cy = ox + tx * SCALE + SCALE // 2, oy + (196 + ty) * SCALE + SCALE // 2
                    y0, x0 = cy - r, cx - r
                    sub = canvas[y0 : y0 + 2 * r + 1, x0 : x0 + 2 * r + 1].astype(np.int32)
                    if sub.shape[:2] == fill.shape:
                        sub[fill] = (sub[fill] * 45 + np.array([255, 255, 255]) * 55) // 100
                        sub[ring] = (sub[ring] * 20 + np.array([247, 148, 29]) * 80) // 100
                        canvas[y0 : y0 + 2 * r + 1, x0 : x0 + 2 * r + 1] = sub.astype(np.uint8)
            p.stdin.write(canvas.tobytes())
        p.stdin.close()
        p.wait()

    if os.environ.get("STYLUS_ONLY"):
        encode(f"{outdir}/{name}.mp4", True, True)
    else:
        encode(f"{outdir}/{name}.mp4", False, True)
        encode(f"{outdir}/{name} (stylus).mp4", True, True)
        encode(f"{outdir}/{name} (silent).mp4", False, False)
    print(name, n, "frames", f"{n / FPS:.1f}s")


if __name__ == "__main__":
    main()
