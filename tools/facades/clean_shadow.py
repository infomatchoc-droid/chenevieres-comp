exec(open('clean_db160.py').read().split("# 1) VU")[0].replace("db160_mock.png", "shadow_mock.png").replace("Y0, Y1 = 212, 826", "Y0, Y1 = 176, 962"))


# 1) aiguilles des deux vu-mètres
for (x0, y0, x1, y1, PX) in ((499, 394, 544, 499, 564.2), (886.5, 394, 929.5, 499, 949.2)):
    m = line_mask((x0, y0), (x1, y1), 10)
    top = m.copy(); top[488:] = 0
    bot = m.copy(); bot[:488] = 0
    normfill(top, 8, lambda gray: gray > 150)
    im = cv2.inpaint(im, bot, 5, cv2.INPAINT_NS)
    PY, PR = 583.8, 180.1
    arc = np.zeros((H, W), np.uint8)
    cv2.ellipse(arc, (int(PX * 16), int(PY * 16)), (int(PR * 16), int(PR * 16)), 0, -115, -102, 255, 2, cv2.LINE_AA, 4)
    arc[:, :int(PX - 60)] = 0; arc[:, int(PX - 35):] = 0
    a = arc.astype(np.float32)[..., None] / 255.0
    im = (im * (1 - a) + np.array([22, 30, 40], np.float32) * a).astype(np.uint8)

# 2) repères
pointer((432.5, 672.5), 20.0, 4, 50, 11)
pointer((647.5, 674.5), 3.0, 4, 48, 11)
pointer((865.5, 671.5), 30.0, 4, 48, 11)
pointer((431.5, 859.5), 39.0, 4, 40, 10)
pointer((644.5, 858.5), 319.5, 4, 44, 10)
pointer((864.5, 861.5), 7.0, 4, 40, 10)
# TRANSFORMER : la tête de poulet entière (pointe et queue)
c = (171.5, 831.5); t = math.radians(34)
m = line_mask((c[0] - 34 * math.sin(t), c[1] + 34 * math.cos(t)), (c[0] + 54 * math.sin(t), c[1] - 54 * math.cos(t)), 34)
angular_fix(m, c, 62)

# 3) valeurs sous les boutons
for (x0, y0, x1, y1) in ((390, 730, 476, 756), (606, 730, 690, 756), (826, 730, 910, 756),
                         (396, 910, 470, 936), (602, 910, 694, 936), (826, 910, 910, 936)):
    mm = np.zeros((H, W), np.uint8); cv2.rectangle(mm, (x0, y0), (x1, y1), 255, -1)
    normfill(mm, 6, lambda gray: gray < 80)

mlev = np.zeros((H, W), np.uint8)
cv2.ellipse(mlev, (172, 356), (22, 22), 0, 0, 360, 255, -1)
cv2.rectangle(mlev, (160, 356), (184, 382), 255, -1)
normfill(mlev, 7, lambda gray: gray < 75)
grain(mlev, 2.5)
cv2.imwrite('shadow_bg_full.png', im)
cv2.imwrite('shadow_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])

orig = cv2.imread('shadow_mock.png')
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

key(127, 487, 251, 551, 'shadow_stage_on.png')
on = cv2.imread('shadow_stage_on.png').astype(np.float32)
cv2.imwrite('shadow_stage_off.png', np.clip(on.mean(axis=2, keepdims=True) * 0.30 + on * 0.10, 0, 255).astype(np.uint8))
key(1023, 623, 1150, 670, 'shadow_pill_on.png')
on = cv2.imread('shadow_pill_on.png').astype(np.float32)
cv2.imwrite('shadow_pill_off.png', np.clip(on.mean(axis=2, keepdims=True) * 0.30 + on * 0.10, 0, 255).astype(np.uint8))
# DUAL-STAGE : levier en haut (a, la maquette) ou en bas (b, retourné autour de la bague, y = 397)
x, yc, R = 172, 397, 61
p = orig[yc - R:yc + R, x - 50:x + 50].copy()          # lignes 336..457
h, w = p.shape[:2]
lab = np.zeros((h, w), np.uint8)
g = cv2.cvtColor(p, cv2.COLOR_BGR2GRAY)
lab[437 - (yc - R):, :] = (g[437 - (yc - R):, :] > 70).astype(np.uint8) * 255
lab = cv2.dilate(lab, np.ones((5, 5), np.uint8))
pc = cv2.inpaint(p, lab, 6, cv2.INPAINT_TELEA)          # le libellé retiré avant de retourner
al = np.zeros((h, w), np.float32)
cv2.ellipse(al, (w // 2, h // 2), (46, 58), 0, 0, 360, 1.0, -1, cv2.LINE_AA)
al[432 - (yc - R):, :] = 0
ball = np.zeros((h, w), np.float32)
cv2.circle(ball, (w // 2, 439 - (yc - R)), 20, 1.0, -1, cv2.LINE_AA)
alb = np.maximum(al, ball)
alb[:372 - (yc - R), :] = 0
cv2.imwrite('shadow_tog_a.png', np.dstack([p, (cv2.GaussianBlur(al, (0, 0), 2.0) * 255).astype(np.uint8)]))
cv2.imwrite('shadow_tog_b.png', np.dstack([cv2.flip(pc, 0), (cv2.GaussianBlur(alb, (0, 0), 2.0) * 255).astype(np.uint8)]))
