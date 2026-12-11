exec(open('clean_db160.py').read().split("# 1) VU")[0].replace("db160_mock.png", "zener_mock.png").replace("Y0, Y1 = 212, 826", "Y0, Y1 = 205, 1098"))


# 1) aiguille du VU (et son ombre)
PX, PY, PR = 552.7, 770.3, 261.8
m = cv2.bitwise_or(line_mask((441, 512), (487, 608), 9), line_mask((436, 520), (480, 608), 8))
normfill(m, 8, lambda gray: gray > 150)
ink = np.array([22, 26, 32], np.float32)
arc = np.zeros((H, W), np.uint8)
cv2.ellipse(arc, (int(PX * 16), int(PY * 16)), (int(PR * 16), int(PR * 16)), 0, -118, -108, 255, 2, cv2.LINE_AA, 4)
arc[:, :426] = 0; arc[:, 456:] = 0
t = math.radians(-24.2)
cv2.line(arc, (int(PX + PR * math.sin(t)), int(PY - PR * math.cos(t))), (int(PX + (PR + 16) * math.sin(t)), int(PY - (PR + 16) * math.cos(t))), 255, 3, cv2.LINE_AA)
a = arc.astype(np.float32)[..., None] / 255.0
im = (im * (1 - a) + ink * a).astype(np.uint8)

# 2) référence de marque dans le sous-titre : ligne effacée (le code la réécrit)
mm = np.zeros((H, W), np.uint8); cv2.rectangle(mm, (360, 314), (896, 340), 255, -1)
normfill(mm, 8, lambda gray: gray < 70)
grain(mm, 2.0)

# 3) repères
for (c, ang, r1, w) in (((327.5, 810.5), 25.5, 50, 10), ((532.5, 807.5), 359.5, 52, 10), ((735.5, 807.5), 27.5, 52, 10),
                        ((324.5, 987.5), 295.5, 42, 9), ((532.5, 987.5), 320.5, 42, 9), ((744.5, 984.5), 16.0, 42, 9),
                        ((971.5, 659.5), 30.5, 44, 10), ((100.5, 963.5), 3.5, 36, 8), ((1167.5, 961.5), 1.5, 36, 8)):
    pointer(c, ang, 2, r1, w)

# 4) valeurs écrites
for (x0, y0, x1, y1) in ((282, 864, 376, 892), (498, 864, 570, 892), (700, 864, 782, 892), (292, 1034, 360, 1062), (492, 1034, 574, 1062),
                         (708, 1034, 784, 1062), (70, 1014, 138, 1043), (1136, 1014, 1204, 1043)):
    mm = np.zeros((H, W), np.uint8); cv2.rectangle(mm, (x0, y0), (x1, y1), 255, -1)
    normfill(mm, 6, lambda gray: gray < 70)

cv2.imwrite('zener_bg_full.png', im)
cv2.imwrite('zener_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])
orig = cv2.imread('zener_mock.png')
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

key(884, 459, 972, 507, 'zener_key_on.png')
key(979, 459, 1065, 507, 'zener_key_off.png')
