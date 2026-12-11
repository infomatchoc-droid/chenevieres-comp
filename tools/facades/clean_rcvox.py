exec(open('clean_db160.py').read().split("# 1) VU")[0].replace("db160_mock.png", "rcvox_mock.png").replace("Y0, Y1 = 212, 826", "Y0, Y1 = 255, 1228"))


# 1) aiguille du VU (blanche sur fond sombre) : inpainting (l'arc clair se prolonge)
m = line_mask((588, 572), (611, 680), 11)
im = cv2.inpaint(im, m, 7, cv2.INPAINT_NS)
# 2) repères des trois boutons
for (c, ang, r1) in (((352.5, 921.5), 32.5, 84), ((635.5, 922.5), 0.5, 84), ((915.5, 921.5), 124.0, 84)):
    pointer(c, ang, 2, r1, 13)
# 3) texte de la pastille (nom d'un produit réel) : effacé, le code écrit le mode
mm = np.zeros((H, W), np.uint8); cv2.rectangle(mm, (462, 384), (796, 416), 255, -1)
normfill(mm, 6, lambda gray: gray < 110)
cv2.imwrite('rcvox_bg_full.png', im)
cv2.imwrite('rcvox_bg.jpg', im[Y0:Y1], [cv2.IMWRITE_JPEG_QUALITY, 92])
