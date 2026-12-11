import cv2, numpy as np, math, sys
im = cv2.imread(sys.argv[1]).astype(int)
B, G, R = im[..., 0], im[..., 1], im[..., 2]
def fitc(P):
    P = np.array(P, float)
    A = np.c_[2 * P[:, 0], 2 * P[:, 1], np.ones(len(P))]; b = (P ** 2).sum(1)
    cx, cy, c = np.linalg.lstsq(A, b, rcond=None)[0]
    return cx, cy, math.sqrt(c + cx * cx + cy * cy)
for name, gx, gy, rad in [tuple(a.split(':')) for a in sys.argv[2:]]:
    gx, gy, rad = float(gx), float(gy), float(rad)
    ys, xs = np.mgrid[int(gy - rad):int(gy + rad), int(gx - rad):int(gx + rad)]
    d = np.hypot(xs - gx, ys - gy) < rad
    r, g, b = R[ys, xs], G[ys, xs], B[ys, xs]
    orange = d & (r > 170) & (g > 70) & (g < 170) & (b < 70)
    white = d & (r > 205) & (g > 195) & (b > 170)
    out = f'{name}: '
    if orange.sum() > 30:
        cx, cy, rr = fitc(np.c_[xs[orange], ys[orange]])
        out += f'ring c=({cx:.1f},{cy:.1f}) R={rr:.1f} n={orange.sum()} '
        ang = np.degrees(np.arctan2(xs[orange] - cx, -(ys[orange] - cy))) % 360
        out += f'arc {np.percentile(ang,1):.0f}..{np.percentile(ang,99):.0f} '
    else:
        cx, cy = gx, gy
    wx, wy = xs[white], ys[white]
    rr2 = np.hypot(wx - cx, wy - cy)
    sel = rr2 < rad * 0.62
    if sel.sum() > 5:
        a = np.degrees(np.arctan2(wx[sel] - cx, -(wy[sel] - cy))) % 360
        out += f'ptr ang~{np.median(a):.1f} r {rr2[sel].min():.0f}..{rr2[sel].max():.0f} n={sel.sum()}'
    # traits blancs hors anneau (graduations)
    tk = (rr2 > rad * 0.62)
    if tk.sum():
        a = np.sort(np.degrees(np.arctan2(wx[tk] - cx, -(wy[tk] - cy))) % 360)
        cl = []; cur = [a[0]]
        for v in a[1:]:
            if v - cur[-1] < 2.5: cur.append(v)
            else: cl.append(cur); cur = [v]
        cl.append(cur)
        out += '\n   ticks ' + ' '.join(f'{np.mean(c):.0f}({len(c)})' for c in cl if len(c) >= 4)
    print(out)
