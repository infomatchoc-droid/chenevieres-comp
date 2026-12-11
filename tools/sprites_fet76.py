import cv2, numpy as np
im = cv2.imread('fet76_mock.png')
rng = np.random.default_rng(3)
def clean(s, fx=(0.16, 0.84), fy=(0.18, 0.84)):
    s = s.astype(np.float32); h, w = s.shape[:2]
    x0, x1 = int(w*fx[0]), int(w*fx[1]); y0, y1 = int(h*fy[0]), int(h*fy[1])
    out = s.copy()
    L = s[y0:y1, x0-6:x0].mean(axis=1); R = s[y0:y1, x1:x1+6].mean(axis=1)
    t = np.linspace(0, 1, x1-x0)[None, :, None]
    fill = L[:, None, :]*(1-t) + R[:, None, :]*t
    fill = cv2.GaussianBlur(fill, (0, 0), 2)
    sd = s[y0:y1, x0-6:x0].std() * 0.35
    fill += rng.normal(0, sd, fill.shape[:2])[..., None]
    m = np.zeros((h, w), np.float32); m[y0:y1, x0:x1] = 1
    m = cv2.GaussianBlur(m, (0, 0), 2.5)[..., None]
    big = np.zeros_like(s); big[y0:y1, x0:x1] = fill
    # bords du remplissage : on prolonge pour que le fondu ne prenne pas de noir
    big = np.where(m > 0, big, s)
    big[y0:y1, x0:x1] = fill
    out = s*(1-m) + big*m
    return np.clip(out, 0, 255).astype(np.uint8)
def clean2(s):
    h, w = s.shape[:2]
    g = cv2.cvtColor(s, cv2.COLOR_BGR2GRAY).astype(np.int16)
    med = cv2.medianBlur(cv2.cvtColor(s, cv2.COLOR_BGR2GRAY), 31).astype(np.int16)
    m = np.zeros((h, w), np.uint8)
    y0, y1, x0, x1 = int(h*.16), int(h*.86), int(w*.12), int(w*.88)
    m[y0:y1, x0:x1] = (np.abs(g - med)[y0:y1, x0:x1] > 9).astype(np.uint8) * 255
    m = cv2.dilate(m, np.ones((7, 7), np.uint8))
    m[:y0] = 0; m[y1:] = 0; m[:, :x0] = 0; m[:, x1:] = 0
    r = cv2.inpaint(s, m, 9, cv2.INPAINT_NS)
    # lissage doux de l'intérieur pour effacer les restes, puis un grain léger
    inner = np.zeros((h, w), np.float32); inner[y0:y1, x0:x1] = 1
    inner = cv2.GaussianBlur(inner, (0, 0), 3)[..., None]
    sm = cv2.bilateralFilter(r, 9, 30, 9).astype(np.float32)
    sm = cv2.GaussianBlur(sm, (0, 0), 2.2)
    sm += rng.normal(0, 2.0, (h, w))[..., None]
    return np.clip(r*(1-inner) + sm*inner, 0, 255).astype(np.uint8)
def sprite(box, name):
    x0, y0, x1, y1 = box
    cv2.imwrite(name, clean2(im[y0:y1, x0:x1].copy()))
sprite((105, 760, 200, 826), 'btn_ratio_off.png')
sprite((208, 760, 303, 826), 'btn_ratio_on.png')
sprite((1049, 772, 1170, 822), 'btn_meter_off.png')
sprite((1049, 712, 1170, 764), 'btn_meter_on.png')
off = cv2.imread('btn_ratio_off.png')
sprite((510, 1060, 649, 1117), 'btn_on_off.png')
o = cv2.imread('btn_on_off.png'); on = cv2.imread('btn_meter_on.png')
cv2.imwrite('btn_on_on.png', cv2.resize(on, (o.shape[1], o.shape[0]), interpolation=cv2.INTER_CUBIC))
