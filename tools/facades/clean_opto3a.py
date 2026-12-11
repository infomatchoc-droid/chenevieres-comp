import cv2, numpy as np, math
im = cv2.imread('opto3a_mock.png')
H, W = im.shape[:2]
Y0, Y1 = 112, 1254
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


# 1) aiguille du VU (et son ombre à gauche)
PX, PY, PR = 629.2, 647.3, 350.6
m = cv2.bitwise_or(line_mask((507, 283), (521, 310), 7), line_mask((516, 302), (585, 435), 13))
m = cv2.bitwise_or(m, line_mask((500, 294), (574, 437), 10))
top = m.copy(); top[424:] = 0
bot = m.copy(); bot[:424] = 0
w = ((cv2.dilate(m, np.ones((5, 5), np.uint8)) == 0) & (cv2.cvtColor(im, cv2.COLOR_BGR2GRAY) > 170)).astype(np.float32)
num = cv2.GaussianBlur(im.astype(np.float32) * w[..., None], (0, 0), 6)
den = cv2.GaussianBlur(w, (0, 0), 6)[..., None]
fill = num / np.maximum(den, 1e-4) + rng.normal(0, 2.2, im.shape)
t = cv2.GaussianBlur(top, (5, 5), 0).astype(np.float32)[..., None] / 255.0
im = np.clip(im * (1 - t) + fill * t, 0, 255).astype(np.uint8)
im = cv2.inpaint(im, bot, 6, cv2.INPAINT_NS)
for i, x in enumerate(range(560, 600)):
    sx = 604 + (i % 16)
    a = min(1.0, (i + 1) / 6, (600 - x) / 6)
    im[414:446, x] = (im[414:446, sx].astype(np.float32) * a + im[414:446, x].astype(np.float32) * (1 - a)).astype(np.uint8)
arc = np.zeros((H, W), np.uint8)
cv2.ellipse(arc, (int(PX * 16), int(PY * 16)), (int(PR * 16), int(PR * 16)), 0, -113, -102, 255, 2, cv2.LINE_AA, 4)
arc[:, :495] = 0; arc[:, 545:] = 0
a = arc.astype(np.float32)[..., None] / 255.0
im = (im * (1 - a) + np.array([22, 30, 40], np.float32) * a).astype(np.uint8)

# 2) repères des boutons
pointer((262, 733), 47, 14, 84, 11)        # GAIN
pointer((628, 735), 333, 14, 88, 11)       # PEAK REDUCTION
pointer((1002, 728), 132, 14, 78, 11)      # MIX
pointer((429, 1068), 210, 8, 48, 8)        # ATTACK
pointer((663, 1063), 0, 2, 45, 9)          # RELEASE (deux repères sur la maquette)
pointer((663, 1063), 333, 2, 45, 9)
pointer((885, 1065), 141, 10, 48, 8)       # RATIO

cv2.imwrite('opto3a_bg_full.png', im)
cv2.imwrite('opto3a_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])

# 3) inverseurs
orig = cv2.imread('opto3a_mock.png')
def disc_alpha(R, inner):
    a = np.zeros((2 * R, 2 * R), np.float32)
    cv2.circle(a, (R, R), inner, 1.0, -1, cv2.LINE_AA)
    return (cv2.GaussianBlur(a, (0, 0), 2.0) * 255).astype(np.uint8)
# COMP (levier en haut) / LIMIT (retourné)
x, y, R = 208, 1083, 37
p = orig[y - R:y + R, x - R:x + R].copy()
al = disc_alpha(R, R - 4)
cv2.imwrite('opto3a_tog_comp_a.png', np.dstack([p, al]))
cv2.imwrite('opto3a_tog_comp_b.png', np.dstack([cv2.flip(p, 0), al]))
# EMPHASIS : levier penché à gauche (OFF) ou à droite (ON) ; le trait au-dessus est retiré avant de tourner
x, y, R = 1123, 1086, 50
p = orig[y - R:y + R, x - R:x + R].copy()
mt = np.zeros(p.shape[:2], np.uint8); cv2.rectangle(mt, (R - 5, 0), (R + 4, R - 43), 255, -1)
p = cv2.inpaint(p, mt, 4, cv2.INPAINT_TELEA)
al = disc_alpha(R, R - 6)
for name, ang in (("b", 30), ("a", -30)):   # cv2 : angle positif = sens antihoraire
    M = cv2.getRotationMatrix2D((R - 0.5, R - 0.5), ang, 1.0)
    cv2.imwrite(f'opto3a_tog_emph_{name}.png', np.dstack([cv2.warpAffine(p, M, (2 * R, 2 * R), borderMode=cv2.BORDER_REFLECT), al]))
