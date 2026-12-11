exec(open('clean_db160.py').read().split("# 1) VU")[0].replace("db160_mock.png", "rcren_mock.png").replace("Y0, Y1 = 212, 826", "Y0, Y1 = 232, 1100"))


light = lambda gray: gray > 150
# 1) repères (traits blancs sur boutons sombres)
for (c, ang, r1) in (((339.5, 738.5), 27.5, 52), ((542.5, 737.5), 3.5, 52), ((740.5, 740.5), 30.5, 52), ((406.5, 961.5), 306.0, 48),
                     ((668.5, 962.5), 20.5, 46), ((128.5, 977.5), 1.5, 40), ((1129.5, 976.5), 359.5, 40)):
    pointer(c, ang, 2, r1, 10)
# 2) petits arcs orange au-dessus de THRESHOLD et MAKE UP
hsv = cv2.cvtColor(im, cv2.COLOR_BGR2HSV)
mm = (((hsv[..., 0] > 5) & (hsv[..., 0] < 30) & (hsv[..., 1] > 80)).astype(np.uint8) * 255)
keep = np.zeros((H, W), np.uint8)
cv2.rectangle(keep, (300, 660), (400, 710), 255, -1); cv2.rectangle(keep, (700, 660), (800, 710), 255, -1)
mm = cv2.dilate(cv2.bitwise_and(mm, keep), np.ones((5, 5), np.uint8))
normfill(mm, 6, light)
# 3) valeurs écrites et sous-titre (nom d'un produit réel)
for (x0, y0, x1, y1) in ((290, 806, 392, 834), (506, 806, 582, 834), (694, 806, 790, 834), (360, 1025, 456, 1054), (626, 1025, 714, 1054),
                         (92, 1030, 170, 1058), (1090, 1030, 1170, 1058), (404, 346, 854, 376)):
    mm = np.zeros((H, W), np.uint8); cv2.rectangle(mm, (x0, y0), (x1, y1), 255, -1)
    normfill(mm, 7, light)
grain(mm, 1.5)
cv2.imwrite('rcren_bg_full.png', im)
cv2.imwrite('rcren_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])
orig = cv2.imread('rcren_mock.png')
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

key(879, 730, 1003, 781, 'rcren_pill_off.png')
off = cv2.imread('rcren_pill_off.png').astype(np.float32)
gray = off.mean(axis=2, keepdims=True) / 255.0
on = np.clip(gray * np.array([60, 175, 250], np.float32) * 1.15, 0, 255)
edge = gray[..., 0] < 0.45
on[edge] = off[edge] * 0.8
cv2.imwrite('rcren_pill_on.png', on.astype(np.uint8))
