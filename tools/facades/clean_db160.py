import cv2, numpy as np, math
im = cv2.imread('db160_mock.png')
H, W = im.shape[:2]
Y0, Y1 = 212, 826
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




# 1) VU : aiguille et logo de marque effacés (cadran clair)
m = line_mask((1216, 340), (1247, 486), 9)
cv2.rectangle(m, (1204, 388), (1306, 449), 255, -1)
cv2.rectangle(m, (1224, 446), (1284, 476), 255, -1)
top = m.copy(); top[478:] = 0
bot = m.copy(); bot[:478] = 0
normfill(top, 18, lambda gray: gray > 140)
im = cv2.inpaint(im, bot, 6, cv2.INPAINT_NS)
PX, PY, PR = 1251.8, 632.7, 279.0
ink = np.array([28, 30, 34], np.float32)
arc = np.zeros((H, W), np.uint8)
cv2.ellipse(arc, (int(PX * 16), int(PY * 16)), (int(PR * 16), int(PR * 16)), 0, -100, -92, 255, 2, cv2.LINE_AA, 4)
arc[:, :1206] = 0; arc[:, 1232:] = 0
a = arc.astype(np.float32)[..., None] / 255.0
im = (im * (1 - a) + ink * a).astype(np.uint8)

# 2) logos de marque sur la façade
for (x0, y0, x1, y1) in ((226, 556, 447, 618), (1256, 674, 1424, 731)):
    m = np.zeros((H, W), np.uint8); cv2.rectangle(m, (x0, y0), (x1, y1), 255, -1)
    normfill(m, 9, lambda gray: gray < 60)
    grain(m, 2.0)

# 3) repères : trait sombre sur le chapeau, trait blanc sur la jupe, et les reflets parasites
def silver(c, R, extra):
    pointer(c, 0, 14, R + 20, 10)
    for ang, r0, r1 in extra: pointer(c, ang, r0, r1, 10)
silver((340.5, 398.5), 51, [(70.7, 44, 62), (211.7, 46, 66), (50, 32, 46)])
silver((607.5, 402.5), 48, [(225, 30, 60)])
silver((877.5, 403.5), 48, [(63, 26, 58), (99.7, 44, 62)])
pointer((582.5, 718.5), 26, 0, 30, 8)
pointer((837.5, 716.5), 32, 0, 30, 8)
pointer((107.5, 700.5), 0, 18, 33, 7)
pointer((1580.5, 700.5), 0, 18, 33, 7)

# 4) valeurs écrites
for (x0, y0, x1, y1) in ((295, 494, 386, 518), (563, 494, 654, 518), (833, 494, 924, 518),
                         (542, 777, 622, 801), (799, 777, 877, 801), (76, 743, 140, 768), (1549, 743, 1613, 768)):
    m = np.zeros((H, W), np.uint8); cv2.rectangle(m, (x0, y0), (x1, y1), 255, -1)
    normfill(m, 5, lambda gray: gray < 60)

cv2.imwrite('db160_bg_full.png', im)
cv2.imwrite('db160_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])

# 5) touches : lampes du vu-mètre (sans texte) et MODE (texte effacé)
orig = cv2.imread('db160_mock.png')
cv2.imwrite('db160_lamp_off.png', orig[571:612, 1086:1169])
cv2.imwrite('db160_lamp_on.png', orig[570:612, 1222:1304])
def key(x0, y0, x1, y1, name):
    s = orig[y0:y1, x0:x1].copy(); h, w = s.shape[:2]
    g = cv2.cvtColor(s, cv2.COLOR_BGR2GRAY).astype(np.int16)
    med = cv2.medianBlur(cv2.cvtColor(s, cv2.COLOR_BGR2GRAY), 31).astype(np.int16)
    m = np.zeros((h, w), np.uint8)
    ya, yb, xa, xb = int(h * .15), int(h * .85), 6, w - 6
    m[ya:yb, xa:xb] = (np.abs(g - med)[ya:yb, xa:xb] > 5).astype(np.uint8) * 255
    m = cv2.dilate(m, np.ones((9, 9), np.uint8))
    m[:ya] = 0; m[yb:] = 0; m[:, :xa] = 0; m[:, xb:] = 0
    r = cv2.inpaint(s, m, 9, cv2.INPAINT_NS)
    inner = np.zeros((h, w), np.float32); inner[ya:yb, xa + 2:xb - 2] = 1
    inner = cv2.GaussianBlur(inner, (0, 0), 3)[..., None]
    sm = cv2.GaussianBlur(cv2.bilateralFilter(r, 9, 30, 9).astype(np.float32), (0, 0), 2.2) + rng.normal(0, 2.0, (h, w, 1))
    cv2.imwrite(name, np.clip(r * (1 - inner) + sm * inner, 0, 255).astype(np.uint8))
key(332, 711, 417, 754, 'db160_key_off.png')
key(244, 711, 332, 754, 'db160_key_on.png')
