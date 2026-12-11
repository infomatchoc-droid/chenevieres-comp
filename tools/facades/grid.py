import sys
from PIL import Image, ImageDraw
im=Image.open(sys.argv[1]).convert('RGB')
x0,y0,x1,y1,k=map(int,sys.argv[2:7])
c=im.crop((x0,y0,x1,y1)).resize(((x1-x0)*k,(y1-y0)*k),Image.NEAREST)
d=ImageDraw.Draw(c)
for x in range((x0//10+1)*10,x1,10):
    d.line([((x-x0)*k,0),((x-x0)*k,c.height)],fill=(0,255,255) if x%50 else (255,0,255),width=1)
    if x%50==0: d.text(((x-x0)*k+2,2),str(x),fill=(255,0,255))
for y in range((y0//10+1)*10,y1,10):
    d.line([(0,(y-y0)*k),(c.width,(y-y0)*k)],fill=(0,255,255) if y%50 else (255,0,255),width=1)
    if y%50==0: d.text((2,(y-y0)*k+2),str(y),fill=(255,0,255))
c.save(sys.argv[7])
