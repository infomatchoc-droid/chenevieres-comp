exec(open('clean_db160.py').read().split("# 1) VU")[0].replace("db160_mock.png", "varimu_mock.png").replace("Y0, Y1 = 212, 826", "Y0, Y1 = 190, 1132"))

# 1) aiguille du VU (elle s'arrête au-dessus de « COMPRESSION »)
PX, PY, PR = 621.4, 747.8, 317.0
m = line_mask((541, 421), (576, 514), 10)
normfill(m, 8, lambda gray: gray > 150)
ink = np.array([22, 30, 40], np.float32)
arc = np.zeros((H, W), np.uint8)
cv2.ellipse(arc, (int(PX * 16), int(PY * 16)), (int(PR * 16), int(PR * 16)), 0, -108, -99, 255, 2, cv2.LINE_AA, 4)
arc[:, :530] = 0; arc[:, 556:] = 0
a = arc.astype(np.float32)[..., None] / 255.0
im = (im * (1 - a) + ink * a).astype(np.uint8)

# 2) repères
pointer((360.0, 711.0), 29.0, 4, 66, 12)
pointer((629.0, 713.0), 0.0, 4, 54, 12)
pointer((899.0, 709.0), 34.4, 4, 66, 12)
pointer((376.5, 996.5), 342.0, 4, 64, 12)
pointer((876.5, 995.5), 339.0, 4, 64, 12)
pointer((110.5, 966.5), 11.0, 2, 32, 8)
pointer((1140.5, 966.5), 359.5, 2, 32, 8)

# 3) valeurs écrites en doré
for (x0, y0, x1, y1) in ((306, 782, 418, 816), (580, 778, 676, 812), (846, 782, 950, 816), (320, 1064, 434, 1098),
                         (826, 1064, 930, 1098), (78, 1011, 148, 1041), (1108, 1011, 1176, 1041)):
    mm = np.zeros((H, W), np.uint8); cv2.rectangle(mm, (x0, y0), (x1, y1), 255, -1)
    normfill(mm, 6, lambda gray: gray < 70)

cv2.imwrite('varimu_bg_full.png', im)
cv2.imwrite('varimu_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])

# 4) pastilles ON / AUTO : allumée (texte effacé) et éteinte (assombrie)
orig = cv2.imread('varimu_mock.png')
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
p = orig[968:1012, 574:680].copy()
gp = cv2.cvtColor(p, cv2.COLOR_BGR2GRAY).astype(np.int16)
med = cv2.medianBlur(cv2.cvtColor(p, cv2.COLOR_BGR2GRAY), 21).astype(np.int16)
mk = ((med - gp) > 22).astype(np.uint8) * 255
mk[:9] = 0; mk[-9:] = 0; mk[:, :24] = 0; mk[:, -24:] = 0
mk = cv2.dilate(mk, np.ones((5, 5), np.uint8))
p = cv2.inpaint(p, mk, 5, cv2.INPAINT_TELEA)
cv2.imwrite('varimu_pill_on.png', p)
on = cv2.imread('varimu_pill_on.png').astype(np.float32)
g = on.mean(axis=2, keepdims=True)
off = np.clip(g * 0.30 + on * 0.10, 0, 255)
cv2.imwrite('varimu_pill_off.png', off.astype(np.uint8))
