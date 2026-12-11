exec(open('clean_db160.py').read().split("# 1) VU")[0].replace("db160_mock.png", "fair_mock.png").replace("Y0, Y1 = 212, 826", "Y0, Y1 = 172, 1250"))

# 1) aiguille du VU
PX, PY, PR = 624.8, 730.9, 330.6
m = cv2.bitwise_or(line_mask((520, 398), (575, 523), 9), line_mask((513, 408), (567, 523), 9))
top = m.copy(); top[512:] = 0
bot = m.copy(); bot[:512] = 0
normfill(top, 8, lambda gray: gray > 150)
im = cv2.inpaint(im, bot, 6, cv2.INPAINT_NS)
for i, x in enumerate(range(556, 590)):
    sx = 596 + (i % 14)
    a = min(1.0, (i + 1) / 6, (590 - x) / 6)
    im[505:530, x] = (im[505:530, sx].astype(np.float32) * a + im[505:530, x].astype(np.float32) * (1 - a)).astype(np.uint8)
ink = np.array([24, 30, 40], np.float32)
arc = np.zeros((H, W), np.uint8)
cv2.ellipse(arc, (int(PX * 16), int(PY * 16)), (int(PR * 16), int(PR * 16)), 0, -112, -103, 255, 2, cv2.LINE_AA, 4)
arc[:, :512] = 0; arc[:, 538:] = 0
a = arc.astype(np.float32)[..., None] / 255.0
im = (im * (1 - a) + ink * a).astype(np.uint8)

# 2) repères des six boutons (noirs à repère crème)
pointer((193.5, 503.5), 50.0, 4, 60, 12)
pointer((1065.5, 504.5), 59.5, 4, 60, 12)
pointer((240.5, 780.5), 59.0, 4, 56, 12)
pointer((492.5, 777.5), 26.5, 4, 56, 12)
pointer((763.5, 779.5), 61.5, 4, 56, 12)
pointer((1017.5, 781.5), 35.0, 4, 56, 12)

cv2.imwrite('fair_bg_full.png', im)
cv2.imwrite('fair_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])

# 3) inverseur METER : levier penché vers GAIN REDUCTION (a) ou OUTPUT LEVEL (b)
orig = cv2.imread('fair_mock.png')
x, y, R = 244, 982, 34
p = orig[y - R:y + R, x - R:x + R].copy()
a = np.zeros((2 * R, 2 * R), np.float32); cv2.circle(a, (R, R), R - 6, 1.0, -1, cv2.LINE_AA)
al = (cv2.GaussianBlur(a, (0, 0), 2.0) * 255).astype(np.uint8)
for name, ang in (("a", 28), ("b", -28)):
    M = cv2.getRotationMatrix2D((R - 0.5, R - 0.5), ang, 1.0)
    cv2.imwrite(f'fair_tog_{name}.png', np.dstack([cv2.warpAffine(p, M, (2 * R, 2 * R), borderMode=cv2.BORDER_REFLECT), al]))
