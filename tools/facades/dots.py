import cv2, numpy as np, math, sys
im = cv2.imread(sys.argv[1]); g = cv2.cvtColor(im, cv2.COLOR_BGR2GRAY).astype(float)
for a in sys.argv[2:]:
    n, x, y, r0, r1 = a.split(':'); x, y, r0, r1 = map(float, (x, y, r0, r1))
    prof = []
    for d10 in range(0, 3600, 5):
        t = math.radians(d10 / 10)
        prof.append(max(g[int(round(y - r * math.cos(t))), int(round(x + r * math.sin(t)))] for r in np.arange(r0, r1, 1)))
    prof = np.array(prof); ang = np.arange(0, 360, 0.5)
    on = prof > 170
    cl = []; cur = []
    for i in range(len(ang)):
        if on[i]: cur.append(ang[i])
        elif cur: cl.append(cur); cur = []
    if cur: cl.append(cur)
    print(n, ' '.join(f'{np.mean(c):.0f}' for c in cl if len(c) >= 2))
