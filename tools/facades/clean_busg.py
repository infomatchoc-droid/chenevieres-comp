import cv2, numpy as np, math
im = cv2.imread('busg_mock.png')
H, W = im.shape[:2]
Y0, Y1 = 232, 1122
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


# 1) aiguille du VU (cachée derrière « COMPRESSION » sur la maquette : on n'efface pas la ligne de texte)
PX, PY, PR = 639.2, 777.3, 399.8
m = line_mask((562, 362), (606, 526), 9)
m[476:498] = 0
top = m.copy(); top[512:] = 0
bot = m.copy(); bot[:512] = 0
normfill(top)
im = cv2.inpaint(im, bot, 6, cv2.INPAINT_NS)
ink = np.array([24, 28, 34], np.float32)
arc = np.zeros((H, W), np.uint8)
cv2.ellipse(arc, (int(PX * 16), int(PY * 16)), (int(PR * 16), int(PR * 16)), 0, -104, -96, 255, 2, cv2.LINE_AA, 4)
arc[:, :552] = 0; arc[:, 582:] = 0
a = arc.astype(np.float32)[..., None] / 255.0
im = (im * (1 - a) + ink * a).astype(np.uint8)

# 2) repères des boutons
pointer((266.5, 801.5), 36.0, 10, 59, 11)    # THRESHOLD
pointer((503.5, 799.5), 9.5, 8, 60, 11)      # RATIO
pointer((749.5, 801.5), 33.5, 9, 58, 11)     # ATTACK
pointer((1002.5, 802.5), 19.5, 11, 59, 11)   # RELEASE
pointer((280.5, 1024.5), 31.0, 9, 38, 10)    # SC FILTER
pointer((885.5, 1022.5), 218.5, 7, 34, 10)   # MIX
pointer((1092.5, 1022.5), 21.0, 10, 41, 10)  # MAKE UP

cv2.imwrite('busg_bg_full.png', im)
cv2.imwrite('busg_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])

# 3) touche OFF du filtre : sans texte ; version allumée teintée ambre
orig = cv2.imread('busg_mock.png')
s = orig[1002:1053, 97:190].copy()
h, w = s.shape[:2]
g = cv2.cvtColor(s, cv2.COLOR_BGR2GRAY).astype(np.int16)
med = cv2.medianBlur(cv2.cvtColor(s, cv2.COLOR_BGR2GRAY), 31).astype(np.int16)
mm = np.zeros((h, w), np.uint8)
mm[10:42, 14:80] = (np.abs(g - med)[10:42, 14:80] > 9).astype(np.uint8) * 255
mm = cv2.dilate(mm, np.ones((7, 7), np.uint8))
# la face de la touche est un dégradé vertical : chaque ligne reprend la teinte de ses bords
f = s.astype(np.float32)
for yy in range(7, 45):
    edge = np.concatenate([f[yy, 8:13], f[yy, 81:86]]).mean(axis=0)
    f[yy, 13:81] = edge
alpha = np.zeros((h, w), np.float32); alpha[7:45, 13:81] = 1
alpha = cv2.GaussianBlur(alpha, (0, 0), 2)[..., None]
s = np.clip(s * (1 - alpha) + f * alpha + rng.normal(0, 1.2, s.shape) * alpha, 0, 255).astype(np.uint8)
cv2.imwrite('busg_btn_off.png', s)
gray = cv2.cvtColor(s, cv2.COLOR_BGR2GRAY).astype(np.float32) / 255.0
amber = np.array([50, 172, 255], np.float32)
on = np.clip(gray[..., None] * amber * 1.18, 0, 255)
border = gray < 0.35
on[border] = s[border] * 0.6
cv2.imwrite('busg_btn_on.png', on.astype(np.uint8))
