import cv2, numpy as np, math
im = cv2.imread('tube1b_mock.png')
H, W = im.shape[:2]
Y0, Y1 = 222, 1254
rng = np.random.default_rng(5)

def line_mask(p0, p1, w):
    m = np.zeros((H, W), np.uint8)
    cv2.line(m, tuple(map(int, p0)), tuple(map(int, p1)), 255, w, cv2.LINE_AA)
    return m

def polar_fix(m, apex, R):
    global im
    size = (R * 2, 1440)
    flags = cv2.WARP_POLAR_LINEAR + cv2.INTER_LINEAR
    pol = cv2.warpPolar(im, size, apex, R, flags)
    pm = cv2.warpPolar(m, size, apex, R, cv2.WARP_POLAR_LINEAR + cv2.INTER_NEAREST)
    pm = cv2.dilate(pm, np.ones((9, 3), np.uint8))
    fixed = cv2.inpaint(pol, pm, 6, cv2.INPAINT_TELEA)
    back = cv2.warpPolar(fixed, (W, H), apex, R, flags + cv2.WARP_INVERSE_MAP)
    mm = cv2.GaussianBlur(cv2.dilate(m, np.ones((3, 3), np.uint8)), (5, 5), 0).astype(np.float32)[..., None] / 255.0
    im = (back * mm + im * (1 - mm)).astype(np.uint8)

def angular_fix(m, c, R):
    # déroulé polaire (lignes = angle, colonnes = rayon) ; chaque rayon est réinterpolé le long de l'angle
    global im
    NA = 1440
    flags = cv2.WARP_POLAR_LINEAR + cv2.INTER_LINEAR
    pol = cv2.warpPolar(im, (R, NA), c, R, flags).astype(np.float32)
    pm = cv2.warpPolar(m, (R, NA), c, R, cv2.WARP_POLAR_LINEAR + cv2.INTER_NEAREST) > 0
    pm = cv2.dilate(pm.astype(np.uint8), np.ones((7, 1), np.uint8)) > 0
    out = pol.copy()
    for col in range(R):
        bad = pm[:, col]
        if not bad.any(): continue
        good = np.where(~bad)[0]
        if len(good) < 10: continue
        idx = np.arange(NA)
        for ch in range(3):
            # interpolation circulaire
            gx = np.concatenate([good - NA, good, good + NA]); gy = np.tile(pol[good, col, ch], 3)
            out[bad, col, ch] = np.interp(idx[bad], gx, gy)
    out[pm] += rng.normal(0, 2.0, (pm.sum(), 1))
    back = cv2.warpPolar(np.clip(out, 0, 255).astype(np.uint8), (W, H), c, R, flags + cv2.WARP_INVERSE_MAP)
    mm = cv2.GaussianBlur(cv2.dilate(m, np.ones((3, 3), np.uint8)), (5, 5), 0).astype(np.float32)[..., None] / 255.0
    im = (back * mm + im * (1 - mm)).astype(np.uint8)

def pointer(c, ang, r0, r1, w):
    a = math.radians(ang)
    p0 = (c[0] + r0 * math.sin(a), c[1] - r0 * math.cos(a))
    p1 = (c[0] + r1 * math.sin(a), c[1] - r1 * math.cos(a))
    m = cv2.dilate(line_mask(p0, p1, w), np.ones((5, 5), np.uint8))
    angular_fix(m, c, int(r1 + 25))

def grain(m, sd=3.0):
    global im
    noise = rng.normal(0, sd, im.shape).astype(np.float32)
    mm = cv2.GaussianBlur(m, (5, 5), 0).astype(np.float32)[..., None] / 255.0
    im = np.clip(im + noise * mm, 0, 255).astype(np.uint8)



def normfill(m, sigma=6, bright_ok=lambda gray: gray > 170):
    global im
    gray = cv2.cvtColor(im, cv2.COLOR_BGR2GRAY)
    w = ((cv2.dilate(m, np.ones((5, 5), np.uint8)) == 0) & bright_ok(gray)).astype(np.float32)
    num = cv2.GaussianBlur(im.astype(np.float32) * w[..., None], (0, 0), sigma)
    den = cv2.GaussianBlur(w, (0, 0), sigma)[..., None]
    fill = num / np.maximum(den, 1e-4) + rng.normal(0, 2.2, im.shape)
    t = cv2.GaussianBlur(m, (5, 5), 0).astype(np.float32)[..., None] / 255.0
    im = np.clip(im * (1 - t) + fill * t, 0, 255).astype(np.uint8)

# 1) aiguille du VU et son ombre (à droite)
PX, PY, PR = 627.6, 849.0, 411.6
m = cv2.bitwise_or(line_mask((543, 431), (589, 553), 9), line_mask((537, 442), (583, 553), 9))
top = m.copy(); top[540:] = 0
bot = m.copy(); bot[:540] = 0
normfill(top)
im = cv2.inpaint(im, bot, 6, cv2.INPAINT_NS)
ink = np.array([20, 32, 46], np.float32)
arc = np.zeros((H, W), np.uint8)
cv2.ellipse(arc, (int(PX * 16), int(PY * 16)), (int(PR * 16), int(PR * 16)), 0, -106, -97, 255, 2, cv2.LINE_AA, 4)
arc[:, :532] = 0; arc[:, 560:] = 0
a = arc.astype(np.float32)[..., None] / 255.0
im = (im * (1 - a) + ink * a).astype(np.uint8)

ang = math.radians(-12.1)
p0 = (PX + (PR - 1) * math.sin(ang), PY - (PR - 1) * math.cos(ang)); p1 = (PX + (PR + 16) * math.sin(ang), PY - (PR + 16) * math.cos(ang))
t = line_mask(p0, p1, 3).astype(np.float32)[..., None] / 255.0
im = (im * (1 - 0.85 * t) + ink * 0.85 * t).astype(np.uint8)
for i, x in enumerate(range(570, 598)):
    sx = 540 + (i % 16)
    a = min(1.0, (i + 1) / 6, (598 - x) / 6)
    im[530:566, x] = (im[530:566, sx].astype(np.float32) * a + im[530:566, x].astype(np.float32) * (1 - a)).astype(np.uint8)

# 2) repères des huit boutons (centres relevés sur les anneaux)
pointer((174.5, 739.4), 43, 14, 62, 11)     # THRESHOLD
pointer((436.6, 738.1), 0, 14, 62, 11)      # RATIO
pointer((820.6, 741.1), 25, 14, 62, 11)     # ATTACK
pointer((1075.6, 739.5), 22, 14, 62, 11)    # RELEASE
pointer((196.7, 1059.6), 321, 14, 57, 11)   # KNEE
pointer((481.3, 1059.7), 19, 14, 57, 11)    # MAKE UP
pointer((768.9, 1059.7), 318, 14, 57, 11)   # HP SC
pointer((1060.5, 1059.0), 134.4, 14, 57, 11) # MIX

# 3) valeurs écrites dans les cadres
for (x, y) in ((113, 865), (375, 865), (758, 865), (1017, 865), (423, 1153), (709, 1153), (1003, 1153)):
    m = np.zeros((H, W), np.uint8)
    cv2.rectangle(m, (x + 6, y + 6), (x + 119, y + 35), 255, -1)
    normfill(m, 5, lambda gray: gray < 60)

# 4) voyant FIXED allumé : effacé (le code dessine les deux voyants)
m = np.zeros((H, W), np.uint8); cv2.circle(m, (628, 721), 34, 255, -1)
gray0 = cv2.cvtColor(im, cv2.COLOR_BGR2GRAY)
m[:699] = 0
hsv = cv2.cvtColor(im, cv2.COLOR_BGR2HSV)
neutral = (hsv[..., 1] < 110)
normfill(m, 8, lambda gray: (gray < 70) & neutral)

cv2.imwrite('tube1b_bg_full.png', im)
cv2.imwrite('tube1b_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])

# 5) inverseur MODE : FIXED (levier en haut) / MANUAL (retourné)
orig = cv2.imread('tube1b_mock.png')
x, y, R = 628, 771, 33
p = orig[y - R:y + R, x - R:x + R].copy()
a = np.zeros((2 * R, 2 * R), np.float32); cv2.circle(a, (R, R), R - 4, 1.0, -1, cv2.LINE_AA)
al = (cv2.GaussianBlur(a, (0, 0), 2.0) * 255).astype(np.uint8)
cv2.imwrite('tube1b_tog_a.png', np.dstack([p, al]))
cv2.imwrite('tube1b_tog_b.png', np.dstack([cv2.flip(p, 0), al]))
