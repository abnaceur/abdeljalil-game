"""Set the street's bilingual signage using the same fonts as the city map."""
from functools import lru_cache
from math import sin, cos, pi
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, features

from boulevard_mesh import TEX

# Shop name, Arabic name, type of display, fascia, lettering
SHOPS = [
    ('MIRAGE', 'سراب', 'ceramics', '23484a','ffdfb0'),
    ('NASEEM', 'نسيم', 'scent', '483123','ffd698'),
    ('S A F R A', 'صفرا', 'leather', '272526','f4ede0'),
    ('MIZAN', 'ميزان', 'gallery', '543427','fff1cd'),
    ('TALA', 'تالا', 'ceramics', 'e4d5bb','422d1e'),
    ('QAMAR', 'قمر', 'scent', '25272a','f2d4a0'),
    ('M A R É E', 'مدّ', 'leather', '183638','fff5db'),
    ('DAR   7', 'دار ٧', 'gallery', 'ae7849','fcf5e7'),
    ('L U M A', 'لوما', 'leather', '6a3021','ffebd2'),
    ('S A F R A N', 'زعفران', 'scent','1c3634','ffdba4'),
    ('N O U R', 'نور', 'gallery','e3cbb0','291f21'),
    ('O U D', 'عود', 'scent','2d201a','f3d49a'),
    ('RIMAL', 'رمال', 'ceramics','7f472f','ffedce'),
    ('A T E L I E R', 'مشغل', 'gallery','2e2e31','ffeece'),
    ('BAYT', 'بيت', 'ceramics','344b45','ffdb99'),
    ('D U N E', 'كثبان', 'leather','36251f','ffddbc'),
    ('MISK', 'مسك', 'scent', 'a66442','fff2e0'),
    ('SILK', 'حرير', 'leather','4e2630','ffe7c9'),
    ('LAYALI', 'ليالي', 'ceramics','191f22','f5d39c'),
]

FONT = Path('/usr/share/fonts/truetype/noto')
@lru_cache(maxsize=56)
def font(name,size):
    return ImageFont.truetype(str(FONT/('Noto'+name+'.ttf')),size)

def text_at(pen,center,value,name,px,col,maxwidth):
    while True:
        f = font(name,px)
        x,y,w,h = pen.textbbox((0,0),value,font=f)
        if w-x<=maxwidth:break
        px-=1
    pen.text((center[0]-(x+w)*.5,center[1]-(y+h)*.5),value,fill='#'+col,font=f)

def slot(idx):
    if idx < 20:return (1024*(idx%2),144*(idx//2),1024,144)
    if idx < 24:return (192*(idx-20),1440,192,608)
    return (768,1440+152*(idx-24),1280,152)

def uv(idx):
    x,y,w,h = slot(idx)
    return [((x+u)/2048,(y+v)/2048) for u,v in [(6,6),(w-6,6),(w-6,h-6),(6,h-6)]]

def directory(d):
    # The unused fourth vertical panel is the map in the freestanding cases.
    x,y,w,h=slot(23)
    d.rectangle((x,y,x+w-1,y+h-1),'#17383a')
    ink='fff2d6'
    bronze='ddb976'
    text_at(d,(x+96,y+43),'المارية','SansArabic-Medium',28,ink,159)
    text_at(d,(x+96,y+88),'AL MARYAH','Serif-Medium',24,ink,158)
    d.line((x+25,y+118,x+166,y+118),'#'+bronze,2)
    d.rectangle((x+16,y+162,x+176,y+384),'#e5d9bc')
    d.polygon([(x+16,y+162),(x+31,y+162),(x+31,y+302),(x+70,y+384),(x+16,y+384)],'#598787')
    for a in (57,88):
        d.line((x+a,y+162,x+a,y+384),'#967c51',6)
    for b in (196,294,361):
        d.line((x+31,y+b,x+175,y+b),'#fcf6ea',5)
    for a,b,c,e in ((106,204,168,280),(104,307,160,344),(39,209,49,260),(39,266,49,287)):
        d.rectangle((x+a,y+b,x+c,y+e),'#9a885c')
    d.rectangle((x+39,y+242,x+155,y+256),'#425d56')
    for i,(ar,en) in enumerate([('الغاليريا','The Galleria'),('مواقف السيارات','Car parking')]):
        text_at(d,(x+96,y+423+80*i),ar,'SansArabic-Medium',19,bronze,157)
        text_at(d,(x+96,y+459+80*i),en,'SansDisplay-Medium',21,ink,152)
    d.line((x+59,y+576,x+133,y+576),'#'+bronze,3)
    # Matching bilingual labels on the twin street bins.
    x,y,_,_=slot(19)
    for j,(ar,en,back) in enumerate([('للتدوير','Recycling','176050'),('نفايات عامة','Waste','30383b')]):
        x0=x+512*j
        d.rectangle((x0,y,x0+511,y+143),'#'+back)
        text_at(d,(x0+130,y+69),en,'SansDisplay-Medium',51,ink,222)
        text_at(d,(x0+379,y+69),ar,'SansArabic-Medium',50,ink,216)

def lettering():
    if not features.check('raqm'):
        raise RuntimeError('Use a Pillow build with libraqm for Arabic shaping.')
    sheet=Image.new('RGB',(2048,2048),'#262529')
    d=ImageDraw.Draw(sheet)
    for idx,(name,arabic,style,base,ink) in enumerate(SHOPS):
        x,y,w,h=slot(idx)
        d.rectangle((x,y,x+w-1,y+h-1),'#'+base)
        typeface = 'Serif-Medium' if style in ('ceramics','scent') else 'SansDisplay-Medium'
        text_at(d,(x+396,y+72),name,typeface,85,ink,636)
        text_at(d,(x+821,y+68),arabic,'SansArabic-Medium',62,ink,291)
        d.line([(x+678,y+33),(x+678,y+110)],'#'+ink,2)
    for idx,bg,ink,foil in [(20,'123c40','f7e6c8','d8b47a'),(21,'994128','fff0d7','f0b671'),
                            (22,'e7d6b8','284340','a28053')]:
        x,y,w,h=slot(idx)
        d.rectangle((x,y,x+w-1,y+h-1),'#'+bg)
        x+=w//2
        for i in range(7):
            r=38+7*i
            d.arc((x-r,y+146-r,x+r,y+146+r),180,360,'#'+foil,2)
        d.ellipse((x-29,y+116,x+29,y+174),'#'+foil)
        for i in range(17):
            pts=[(x+j,y+153+6*i+int(8*cos(j*.043-i*.31))) for j in range(-84,85)]
            d.line(pts,'#'+bg,4)
            d.line([(u,v+3) for u,v in pts],'#'+foil,2)
        text_at(d,(x,y+340),'المارية','SansArabic-Medium',41,ink,151)
        text_at(d,(x,y+396),'AL MARYAH','Serif-SemiBold',24,ink,163)
        text_at(d,(x,y+430),'I S L A N D','SansDisplay-Medium',19,ink,154)
        d.line((x-35,y+475,x+35,y+475),'#'+foil,2)
        text_at(d,(x,y+538),'أبوظبي','SansArabic-Regular',28,ink,155)
    for idx,left,right,col in [(24,'THE GALLERIA','الغاليريا','202d30'),(25,'CAR PARK   /   P2','مواقف السيارات','253338'),
                                (26,'AL MARYAH ISLAND','جزيرة المارية','164143'),(27,'AL MARYAH BLVD','بوليفارد المارية','183d45')]:
        x,y,w,h=slot(idx)
        d.rectangle((x,y,x+w-1,y+h-1),'#'+col)
        text_at(d,(x+392,y+75),left,'SansDisplay-SemiBold',75,'ffedce',695)
        text_at(d,(x+1012,y+70),right,'SansArabic-Medium',57,'f7dfb1',491)
    directory(d)
    sheet.save(TEX/'T_MB_Signs.png')

if __name__=='__main__':lettering()
