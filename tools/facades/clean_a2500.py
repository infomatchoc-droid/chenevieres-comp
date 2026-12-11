import cv2, numpy as np, math
im = cv2.imread('a2500_mock.png')
H, W = im.shape[:2]
Y0, Y1 = 222, 1096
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



# 1) aiguille du VU (la ligne « GAIN REDUCTION » n'est pas touchée)
PX, PY, PR = 624.4, 696.3, 324.5
m = cv2.bitwise_or(line_mask((527, 360), (592, 494), 11), line_mask((520, 370), (576, 458), 10))
m[461:476] = 0
top = m.copy(); top[486:] = 0
bot = m.copy(); bot[:486] = 0
normfill(top)
im = cv2.inpaint(im, bot, 6, cv2.INPAINT_NS)
for i, x in enumerate(range(574, 604)):
    sx = 608 + (i % 14)
    a = min(1.0, (i + 1) / 6, (604 - x) / 6)
    im[483:502, x] = (im[483:502, sx].astype(np.float32) * a + im[483:502, x].astype(np.float32) * (1 - a)).astype(np.uint8)
ink = np.array([22, 26, 30], np.float32)
arc = np.zeros((H, W), np.uint8)
cv2.ellipse(arc, (int(PX * 16), int(PY * 16)), (int(PR * 16), int(PR * 16)), 0, -110, -101, 255, 2, cv2.LINE_AA, 4)
arc[:, :522] = 0; arc[:, 552:] = 0
a = arc.astype(np.float32)[..., None] / 255.0
im = (im * (1 - a) + ink * a).astype(np.uint8)

# 2) repères
pointer((373.5, 693.5), 48.0, 6, 66, 12)     # THRESHOLD
pointer((898.5, 692.5), 44.0, 6, 67, 12)     # RATIO
pointer((289.0, 923.5), 319.5, 0, 33, 9)     # ATTACK
pointer((482.0, 926.0), 313.5, 0, 33, 9)     # RELEASE
pointer((96.5, 822.5), 7.0, 2, 36, 9)        # INPUT GAIN
pointer((1150.5, 822.5), 9.5, 4, 36, 9)      # OUTPUT GAIN

# 3) valeurs sous les gains
for (x0, y0, x1, y1) in ((66, 881, 135, 915), (1120, 881, 1189, 915)):
    m = np.zeros((H, W), np.uint8); cv2.rectangle(m, (x0, y0), (x1, y1), 255, -1)
    normfill(m, 6, lambda gray: gray < 70)

# 4) logo bleu effacé (le médaillon de Pistache prend sa place)
hsv = cv2.cvtColor(im, cv2.COLOR_BGR2HSV)
blue = ((hsv[..., 0] > 90) & (hsv[..., 0] < 130) & (hsv[..., 1] > 60)).astype(np.uint8) * 255
blue[:310] = 0; blue[465:] = 0; blue[:, :220] = 0; blue[:, 345:] = 0
blue = cv2.dilate(blue, np.ones((9, 9), np.uint8))
hsv0 = hsv
normfill(blue, 10, lambda gray: (gray < 120) & ~((hsv0[..., 0] > 90) & (hsv0[..., 0] < 130) & (hsv0[..., 1] > 60)))
grain(blue, 4.0)

cv2.imwrite('a2500_bg_full.png', im)
cv2.imwrite('a2500_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])

# 5) touches sans texte : éteinte (MED) et allumée (NORM)
orig = cv2.imread('a2500_mock.png')
def key(x0, y0, x1, y1, name):
    s = orig[y0:y1, x0:x1].copy(); h, w = s.shape[:2]
    g = cv2.cvtColor(s, cv2.COLOR_BGR2GRAY).astype(np.int16)
    med = cv2.medianBlur(cv2.cvtColor(s, cv2.COLOR_BGR2GRAY), 31).astype(np.int16)
    m = np.zeros((h, w), np.uint8)
    ya, yb, xa, xb = int(h * .18), int(h * .84), 7, w - 7
    m[ya:yb, xa:xb] = (np.abs(g - med)[ya:yb, xa:xb] > 9).astype(np.uint8) * 255
    m = cv2.dilate(m, np.ones((7, 7), np.uint8))
    m[:ya] = 0; m[yb:] = 0; m[:, :xa] = 0; m[:, xb:] = 0
    r = cv2.inpaint(s, m, 9, cv2.INPAINT_NS)
    inner = np.zeros((h, w), np.float32); inner[ya:yb, xa + 2:xb - 2] = 1
    inner = cv2.GaussianBlur(inner, (0, 0), 3)[..., None]
    sm = cv2.GaussianBlur(cv2.bilateralFilter(r, 9, 30, 9).astype(np.float32), (0, 0), 2.2) + rng.normal(0, 2.0, (h, w, 1))
    cv2.imwrite(name, np.clip(r * (1 - inner) + sm * inner, 0, 255).astype(np.uint8))
key(673, 900, 737, 958, 'a2500_key_off.png')
key(604, 900, 668, 958, 'a2500_key_on.png')
