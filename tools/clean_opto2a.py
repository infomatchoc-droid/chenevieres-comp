import cv2, numpy as np, math
im = cv2.imread('opto2a_mock.png')
H, W = im.shape[:2]
Y0, Y1 = 215, 1128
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

# 1) aiguille du VU : remplissage par convolution normalisée (garde la teinte du cadran), grain ajouté
m = line_mask((523, 428), (586, 572), 15)
m = cv2.bitwise_or(m, line_mask((529, 428), (592, 572), 13))
top = m.copy(); top[550:] = 0
bot = m.copy(); bot[:550] = 0
w = ((cv2.dilate(m, np.ones((5, 5), np.uint8)) == 0) & (cv2.cvtColor(im, cv2.COLOR_BGR2GRAY) > 170)).astype(np.float32)
num = cv2.GaussianBlur(im.astype(np.float32) * w[..., None], (0, 0), 6)
den = cv2.GaussianBlur(w, (0, 0), 6)[..., None]
fill = num / np.maximum(den, 1e-4) + rng.normal(0, 2.2, im.shape)
t = cv2.GaussianBlur(top, (5, 5), 0).astype(np.float32)[..., None] / 255.0
im = np.clip(im * (1 - t) + fill * t, 0, 255).astype(np.uint8)
im = cv2.inpaint(im, bot, 6, cv2.INPAINT_NS)
# bas de l'aiguille sur le bord de la vitre : colonnes propres recopiées (le bord est horizontal)
y0, y1 = 543, 578
for i, x in enumerate(range(562, 600)):
    sx = 604 + (i % 16)
    a = min(1.0, (i + 1) / 6, (600 - x) / 6)
    im[y0:y1, x] = (im[y0:y1, sx].astype(np.float32) * a + im[y0:y1, x].astype(np.float32) * (1 - a)).astype(np.uint8)
# le signe moins du « -7 », caché par le bout de l'aiguille : recopié depuis celui du « -5 »
src = im[415:428, 563:581].copy()
g = cv2.cvtColor(src, cv2.COLOR_BGR2GRAY)
a = np.clip((150 - g.astype(np.float32)) / 100, 0, 1)[..., None]
a[:, 13:] = 0   # rien du chiffre 5
dst = im[423:436, 518:536].astype(np.float32)
im[423:436, 518:536] = (dst * (1 - a) + src.astype(np.float32) * a).astype(np.uint8)
# l'arc de l'échelle, coupé par l'aiguille : redessiné sur le cercle relevé (centre 633,1 ; 762,3 ; R 314,5)
sh = 4
arc = np.zeros((H, W), np.uint8)
cv2.ellipse(arc, (int(633.1 * 16), int(762.3 * 16)), (int(314.5 * 16), int(314.5 * 16)), 0, -112, -100, 255, 2, cv2.LINE_AA, sh)
arc[:, :505] = 0; arc[:, 570:] = 0
a = arc.astype(np.float32)[..., None] / 255.0
im = (im * (1 - a) + np.array([16, 38, 58], np.float32) * a).astype(np.uint8)
# graduation du -7 (−15,6°), de r = R à R + 14
ang = math.radians(-15.6)
p0 = (633.1 + 314.5 * math.sin(ang), 762.3 - 314.5 * math.cos(ang))
p1 = (633.1 + 329.0 * math.sin(ang), 762.3 - 329.0 * math.cos(ang))
t = line_mask(p0, p1, 2).astype(np.float32)[..., None] / 255.0
im = (im * (1 - t) + np.array([16, 38, 58], np.float32) * t).astype(np.uint8)

# 2) repères GAIN et PEAK REDUCTION
pointer((395, 776), 321.6, 16, 102, 12)
pointer((860, 776), 40.5, 16, 104, 12)

# 3) repères des boutons de gain d'entrée / sortie (verticaux)
for x in (68, 1190):
    m = np.zeros((H, W), np.uint8)
    cv2.rectangle(m, (x - 4, 810), (x + 4, 842), 255, -1)
    im = cv2.inpaint(im, m, 5, cv2.INPAINT_TELEA)

# 4) valeurs « 0.0 dB » sous ces boutons
m = np.zeros((H, W), np.uint8)
cv2.rectangle(m, (36, 884), (102, 915), 255, -1)
cv2.rectangle(m, (1157, 883), (1224, 916), 255, -1)
im = cv2.inpaint(im, m, 6, cv2.INPAINT_TELEA)

# 5) voyant EMPHASIS : effacé (le code le dessine)
m = np.zeros((H, W), np.uint8)
cv2.circle(m, (769, 1021), 22, 255, -1)
im = cv2.inpaint(im, m, 10, cv2.INPAINT_TELEA)
grain(m, 2.5)

cv2.imwrite('opto2a_bg_full.png', im)
cv2.imwrite('opto2a_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])

# 6) inverseurs : état d'origine et état basculé (miroir), en PNG avec un bord fondu
orig = cv2.imread('opto2a_mock.png')
def toggle(c, R, name, flip):
    x, y = c
    patch = orig[y - R:y + R, x - R:x + R].copy()
    alt = cv2.flip(patch, flip)
    a = np.zeros((2 * R, 2 * R), np.float32)
    cv2.circle(a, (R, R), R - 6, 1.0, -1, cv2.LINE_AA)
    a = cv2.GaussianBlur(a, (0, 0), 2.5)
    for p, n in ((patch, 'a'), (alt, 'b')):
        out = np.dstack([p, (a * 255).astype(np.uint8)])
        cv2.imwrite(f'{name}_{n}.png', out)
toggle((436, 1022), 50, 'opto2a_tog_lim', 1)   # a : COMPRESS (levier à gauche), b : LIMIT
toggle((824, 1023), 44, 'opto2a_tog_emph', 0)  # a : levier en haut (ON), b : en bas (OFF)
