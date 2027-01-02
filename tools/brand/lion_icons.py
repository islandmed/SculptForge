#!/usr/bin/env python3
"""The site's lion icons (owner 12-31) from lion/lion-1024.webp: tools/brand/lion_icons.py (needs Pillow). After a change: a new ?v= on every page.
The lion head is made from a CC0 scan by Tina on Poly Haven. No AI image step. The desktop app icon and the shop keep the cube (make_icons.py)."""
import os
from PIL import Image,ImageDraw,ImageFilter,ImageEnhance
H=os.path.dirname(os.path.abspath(__file__));S=Image.open(H+'/lion/lion-1024.webp').convert('RGB');out=os.path.join(H,'..','..','website')
def face(n):  # x0, y0, width in the 1024 px picture: less dark ground round the small ones
    return {16:(70,60,880),24:(60,50,900),32:(50,40,930),48:(40,30,950),64:(30,20,970)}.get(n,(0,0,1024))
def icon(n,rounded=True):
    x,y,w=face(n);im=S.crop((x,y,x+w,y+w)).resize((n,n),Image.LANCZOS)
    if n<=32:im=ImageEnhance.Contrast(ImageEnhance.Brightness(im).enhance(1.35)).enhance(1.1).filter(ImageFilter.UnsharpMask(.6,60,0))
    if not rounded:return im
    m=Image.new('L',(n*8,n*8));ImageDraw.Draw(m).rounded_rectangle((0,0,n*8-1,n*8-1),round(n*8*.2),fill=255);im=im.convert('RGBA');im.putalpha(m.resize((n,n),Image.LANCZOS));return im
j=lambda *p:os.path.join(out,*p)
if __name__=='__main__':
    for n in(16,32,64):icon(n).save(j('img',f'favicon-{n}.png'),optimize=True)
    f=[icon(n) for n in(48,32,16)];f[0].save(j('favicon.ico'),format='ICO',sizes=[i.size for i in f],append_images=f[1:])
    icon(180,False).save(j('img','apple-touch-icon.png'),optimize=True)
    icon(256).save(j('img','icon-256.png'),optimize=True)
    icon(256).save(j('img','app-icon-lion.webp'),quality=88,method=6)  # the Android, iPad and member pages
