exec(open('clean_db160.py').read().split("# 1) VU")[0].replace("db160_mock.png", "pressor_mock.png").replace("Y0, Y1 = 212, 826", "Y0, Y1 = 220, 742"))

# 1) diodes de réduction de gain : effacées, le code les dessine
m = np.zeros((H, W), np.uint8); cv2.rectangle(m, (606, 309), (1034, 342), 255, -1)
normfill(m, 7, lambda gray: gray < 45)
grain(m, 2.0)

# 2) repères : trait sombre sur les chapeaux crème, trait blanc des gains
pointer((343.5, 597.5), 30.6, 4, 57, 10)
pointer((662.5, 606.0), 24.0, 4, 60, 10)
pointer((1001.0, 606.0), 24.0, 4, 60, 10)
pointer((1334.0, 606.0), 26.7, 4, 66, 10)
pointer((64.5, 670.5), 0, 2, 29, 8)
pointer((1625.5, 671.5), 0, 2, 29, 8)

# 3) valeurs sous les gains
for (x0, y0, x1, y1) in ((34, 705, 98, 731), (1594, 705, 1658, 731)):
    m = np.zeros((H, W), np.uint8); cv2.rectangle(m, (x0, y0), (x1, y1), 255, -1)
    normfill(m, 5, lambda gray: gray < 60)

# 4) touches allumées sur la maquette : lueur effacée autour (le code redessine toutes les touches)
for (x0, y0, x1, y1) in ((296, 407, 349, 438), (1352, 311, 1393, 340), (930, 407, 984, 438), (1390, 425, 1425, 448)):
    m = np.zeros((H, W), np.uint8); cv2.rectangle(m, (x0 - 9, y0 - 7), (x1 + 9, y1 + 7), 255, -1)
    keep = np.zeros((H, W), np.uint8); cv2.rectangle(keep, (x0 - 9, y0 - 7), (x1 + 9, y1 + 7), 255, -1)
    hsv = cv2.cvtColor(im, cv2.COLOR_BGR2HSV)
    warm = ((hsv[..., 0] > 5) & (hsv[..., 0] < 40) & (hsv[..., 1] > 70)).astype(np.uint8) * 255
    m = cv2.bitwise_and(cv2.dilate(warm, np.ones((5, 5), np.uint8)), keep)
    normfill(m, 6, lambda gray: (gray < 90) & ~((hsv[..., 0] > 5) & (hsv[..., 0] < 40) & (hsv[..., 1] > 70)))
# 5) libellés imprimés en jaune (touches allumées de la maquette) : remis en blanc comme les autres
for (x0, y0, x1, y1) in ((298, 380, 348, 405), (934, 380, 980, 405), (1395, 398, 1420, 422)):
    roi = im[y0:y1, x0:x1].astype(np.float32)
    lum = roi.max(axis=2, keepdims=True)
    im[y0:y1, x0:x1] = np.clip(lum * np.array([0.93, 0.95, 0.96]), 0, 255).astype(np.uint8)
cv2.imwrite('pressor_bg_full.png', im)
cv2.imwrite('pressor_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])
orig = cv2.imread('pressor_mock.png')
cv2.imwrite('pressor_btn_off.png', orig[406:439, 370:423])
cv2.imwrite('pressor_btn_on.png', orig[406:439, 295:350])
