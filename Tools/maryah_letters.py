"""Typeset bilingual fascia, menu and textile lettering for the scene."""
from PIL import Image, ImageDraw, features
from boulevard_signs import text_at
from maryah import HOME
from maryah_mesh import finish

# Names are original to this game. The letterforms are the Noto types used
# for the larger island map. Independent gutters keep adjacent mips apart.
FASCIA=[
    ('A C T I V E', 'الرياضة للجميع','112b33','b5ef6b'),
    ('AL MARYAH ISLAND','جزيرة المارية','e5e8e3','1b3743'),
    ('T I D E L I N E','تايدلاين','0f4759','fff6de'),
    ('ABU DHABI','أبوظبي','a44232','fff0d4'),
    ('THE GALLERIA','الغاليريا','142b35','edca86'),
    ('WATER GARDEN','حديقة المياه','234348','ffedc6'),
    ('AL MARYAH ISLAND', 'جزيرة المارية','172832','f0c689'),
    ('PROMENADE','الممشى','312e27','f2d5a2'),
    ('M A R É E','مدّ','173849','fbe5be'),
    ('A T E L I E R','مشغل','302521','efc789'),
    ('D U N E','كثبان','864830','ffebca'),
    ('N A S E E M','نسيم','164744','fff1cf')]
MENUS=[
    (('ESPRESSO','إسبريسو'),('ARABIC COFFEE','قهوة عربية'),('SAFFRON LATTE','لاتيه بالزعفران')),
    (('CROISSANT','كرواسون'),('DATE CAKE','كيكة التمر'),('CHOCOLATE TART','تارت الشوكولاتة')),
    (('ROASTED FIGS','تين مشوي'),('FLATBREAD','خبز عربي'),('SHARING PLATE','طبق للمشاركة')),
    (('MINT TEA','شاي بالنعناع'),('LEMONADE','ليموناضة'),('ROSE MILK','حليب بالورد'))]


def slot(i):
    if i<12:
        return (i%2*1024,i//2*160,1024,160)
    if i<16:
        return ((i-12)*512,960,512,736)
    return ((i-16)%2*1024,1696+(i-16)//2*176,1024,176)


def paint(b,i,p,width,height,power=.31):
    x,y,w,h=slot(i)
    uv=[((x+a)/2048,(y+c)/2048) for a,c in [(6,6),(w-6,6),(w-6,h-6),(6,h-6)]]
    b.panel(p,width,-height,finish('ffffff',.49,.03,power),'Lettering',uv=uv)


def make_letters():
    assert features.check('raqm')
    atlas=Image.new('RGB',(2048,2048),'#19202a')
    ink=ImageDraw.Draw(atlas)
    for i,(english,arabic,base,accent) in enumerate(FASCIA):
        x,y,w,h=slot(i)
        ink.rectangle((x,y,x+w-1,y+h-1),'#'+base)
        color='#'+accent
        if i<4:
            for k in range(4):
                u=x+19+k*19
                ink.polygon([(u,y+128),(u+28,y+32),(u+36,y+32),(u+8,y+128)],color)
            text_at(ink,(x+346,y+80),english,'SansDisplay-Bold',76,accent,423)
            text_at(ink,(x+784,y+80),arabic,'SansArabic-Bold',68,accent,386)
        else:
            ink.rectangle((x+16,y+14,x+w-17,y+h-15),outline=color,width=2)
            text_at(ink,(x+291,y+79),english,'Serif-Medium',56,accent,481)
            text_at(ink,(x+790,y+79),arabic,'SansArabic-Medium',66,accent,351)
            for k in range(2):
                u=x+576+k*10
                ink.polygon([(u-7,y+82),(u,y+61),(u+7,y+82),(u,y+103)],color)
    for i,items in enumerate(MENUS):
        x,y,w,h=slot(i+12)
        en,ar,base,accent=FASCIA[i+8]
        ink.rectangle((x,y,x+w-1,y+h-1),'#'+base)
        ink.rectangle((x+16,y+16,x+w-17,y+h-17),outline='#'+accent,width=2)
        ink.rectangle((x+23,y+23,x+w-24,y+h-24),outline='#'+accent,width=1)
        def add(a,b,t,c):
            text_at(ink,(x+256,y+t),b,'SansArabic-Medium',c,accent,405)
            text_at(ink,(x+256,y+t+59),a,'Serif-Medium',int(c*.77),accent,421)
        add(en,ar,80,58)
        for j,(a,b) in enumerate(items):
            yy=y+194+j*154
            ink.line((x+84,yy,x+427,yy),'#'+accent,2)
            add(a,b,243+154*j,39)
        ink.ellipse((x+243,y+647,x+269,y+673),outline='#'+accent,width=3)
    for i,(en,ar) in enumerate([('FOOTBALL','كرة القدم'),('AL MARYAH','المارية'),
                               ('GALLERIA','الغاليريا'),('ADGM','سوق أبوظبي العالمي')]):
        x,y,w,h=slot(16+i)
        ink.rectangle((x,y,x+w-1,y+h-1),'#18343d')
        text_at(ink,(x+267,y+87),en,'SansDisplay-Medium',63,'f9e6c5',416)
        text_at(ink,(x+750,y+87),ar,'SansArabic-Medium',60,'f9e6c5',409)
    atlas.save(HOME/'Textures/T_AMI_Lettering.png')


if __name__=='__main__':
    make_letters()
