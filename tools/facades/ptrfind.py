import cv2, numpy as np, math, sys
im = cv2.imread(sys.argv[1]); g = cv2.cvtColor(im, cv2.COLOR_BGR2GRAY).astype(float)
for a in sys.argv[2:]:
    n, x, y, R = a.split(':'); x, y, R = float(x), float(y), float(R)
    best = []
    for d10 in range(0, 3600, 5):
        t = math.radians(d10 / 10)
        rs = np.linspace(0.3 * R, 0.85 * R, 30)
        v = [g[int(round(y - r * math.cos(t))), int(round(x + r * math.sin(t)))] for r in rs]
        best.append((np.mean(v), d10 / 10))
    best.sort(reverse=True)
    t = math.radians(best[0][1])
    rs = np.arange(2, R, 1)
    v = np.array([g[int(round(y - r * math.cos(t))), int(round(x + r * math.sin(t)))] for r in rs])
    on = rs[v > 190]
    print(n, 'angle', best[0][1], 'r', on.min() if len(on) else None, on.max() if len(on) else None)
