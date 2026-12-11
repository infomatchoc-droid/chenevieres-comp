exec(open('clean_db160.py').read().split("# 1) VU")[0].replace("db160_mock.png", "n3309_mock.png").replace("Y0, Y1 = 212, 826", "Y0, Y1 = 214, 1148"))


# 1) aiguille du VU
m = line_mask((620, 410), (601, 516), 8)
top = m.copy(); top[506:] = 0
bot = m.copy(); bot[:506] = 0
normfill(top, 8, lambda gray: gray > 150)
im = cv2.inpaint(im, bot, 5, cv2.INPAINT_NS)

PX, PY, PR = 596.7, 707.8, 281.1
ink = np.array([22, 26, 32], np.float32)
arc = np.zeros((H, W), np.uint8)
cv2.ellipse(arc, (int(PX * 16), int(PY * 16)), (int(PR * 16), int(PR * 16)), 0, -90, -80, 255, 2, cv2.LINE_AA, 4)
arc[:, :598] = 0; arc[:, 645:] = 0
for ang in (4.4,):
    t = math.radians(ang)
    cv2.line(arc, (int(PX + PR * math.sin(t)), int(PY - PR * math.cos(t))), (int(PX + (PR + 18) * math.sin(t)), int(PY - (PR + 18) * math.cos(t))), 255, 3, cv2.LINE_AA)
a = arc.astype(np.float32)[..., None] / 255.0
im = (im * (1 - a) + ink * a).astype(np.uint8)

# 2) texte parasite en haut à gauche
mm = np.zeros((H, W), np.uint8); cv2.rectangle(mm, (138, 229), (290, 249), 255, -1)
normfill(mm, 7, lambda gray: gray < 90)

# 3) repères (trait sombre sur les chapeaux argent)
for (c, ang, R) in (((320.5, 694.5), 33.0, 48), ((528.5, 693.5), 0.0, 47), ((744.5, 693.5), 32.0, 48), ((319.5, 875.5), 31.5, 47),
                    ((529.5, 874.5), 310.5, 48), ((745.5, 875.5), 48.5, 48), ((826.4, 1058.4), 137.0, 44), ((105.8, 886.9), 358.5, 36), ((1154.1, 887.5), 0.0, 36)):
    pointer(c, ang, 3, R - 2, 10)

# 4) valeurs écrites
for (x0, y0, x1, y1) in ((280, 746, 364, 774), (494, 746, 566, 774), (708, 746, 784, 774), (288, 928, 356, 954), (494, 928, 568, 954),
                         (716, 928, 780, 954), (796, 1108, 860, 1134), (74, 931, 140, 959), (1124, 931, 1190, 959)):
    mm = np.zeros((H, W), np.uint8); cv2.rectangle(mm, (x0, y0), (x1, y1), 255, -1)
    normfill(mm, 6, lambda gray: gray < 90)

cv2.imwrite('n3309_bg_full.png', im)
cv2.imwrite('n3309_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])
orig = cv2.imread('n3309_mock.png')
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

key(324, 1028, 417, 1076, 'n3309_key_off.png')
key(220, 1028, 310, 1076, 'n3309_key_on.png')
