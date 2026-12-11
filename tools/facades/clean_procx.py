exec(open('clean_db160.py').read().split("# 1) VU")[0].replace("db160_mock.png", "procx_mock.png").replace("Y0, Y1 = 212, 826", "Y0, Y1 = 224, 1180"))


# 1) repères des boutons noirs
for (c, ang, r1) in (((293.8, 913.7), 33.5, 58), ((468.5, 914.5), 357.5, 58), ((638.1, 913.8), 347.0, 58), ((806.8, 913.9), 25.0, 58),
                     ((973.2, 913.8), 1.5, 58), ((97.0, 885.6), 355.0, 42), ((1164.3, 885.4), 356.5, 42)):
    pointer(c, ang, 2, r1, 10)

# 2) textes : valeurs sous les boutons, lectures IN / OUT, « 0.0 ms », style
light = lambda gray: gray > 200
for (x0, y0, x1, y1) in ((238, 978, 350, 1008), (414, 978, 520, 1008), (586, 978, 682, 1008), (756, 978, 856, 1008), (920, 978, 1026, 1008),
                         (60, 938, 134, 966), (1126, 938, 1202, 966), (58, 274, 140, 302), (1122, 274, 1206, 302),
                         (484, 1110, 548, 1138), (1040, 1107, 1166, 1139)):
    mm = np.zeros((H, W), np.uint8); cv2.rectangle(mm, (x0, y0), (x1, y1), 255, -1)
    normfill(mm, 6, light)

for (x0, y0, x1, y1) in ((280, 972, 308, 998), (960, 972, 988, 998), (455, 972, 482, 998), (625, 972, 652, 998), (793, 972, 820, 998)):
    mm = np.zeros((H, W), np.uint8); cv2.rectangle(mm, (x0, y0), (x1, y1), 255, -1)
    normfill(mm, 8, light)
cv2.imwrite('procx_bg_full.png', im)
cv2.imwrite('procx_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])
