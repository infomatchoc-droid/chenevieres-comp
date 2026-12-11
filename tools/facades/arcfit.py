import cv2, numpy as np, math, sys, json
im = cv2.imread(sys.argv[1]); g = cv2.cvtColor(im, cv2.COLOR_BGR2GRAY).astype(float)
P = np.array(json.loads(sys.argv[2]), float)
xs = json.loads(sys.argv[3])
def fit(P):
    A = np.c_[2 * P[:, 0], 2 * P[:, 1], np.ones(len(P))]; b = (P ** 2).sum(1)
    cx, cy, c = np.linalg.lstsq(A, b, rcond=None)[0]; return cx, cy, math.sqrt(c + cx * cx + cy * cy)
cx, cy, R = fit(P)
Q = []
for x in xs:
    yp = cy - math.sqrt(R * R - (x - cx) ** 2); ys = np.arange(int(yp - 7), int(yp + 8)); col = g[ys, x]; w = np.clip(110 - col, 0, None)
    if w.sum() > 50: Q.append((x, (ys * w).sum() / w.sum()))
Q = np.array(Q)
for it in range(3):
    cx, cy, R = fit(Q); res = np.hypot(Q[:, 0] - cx, Q[:, 1] - cy) - R; Q = Q[np.abs(res) < 1.5]
print('pivot', round(cx, 1), round(cy, 1), 'R', round(R, 1), 'n', len(Q))
prof = []
for a10 in range(-450, 450):
    a = math.radians(a10 / 10)
    prof.append(np.mean([min(im[int(round(cy - r * math.cos(a))), int(round(cx + r * math.sin(a)))][1], 255) for r in range(int(R) + 4, int(R) + 12)]))
cl = []; cur = []
for i, v in enumerate(prof):
    if v < 110: cur.append(-45 + i / 10)
    elif cur: cl.append((round(np.mean(cur), 1), len(cur))); cur = []
print(cl)
