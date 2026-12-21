"""Rasterise the HUD type atlas once. Shared without platform-specific font rasterizers."""
from assets import *
from PIL import ImageFont,ImageDraw
from pack import interface
def build():
    out=File(DATA/'Type.td')
    out.write(b'TDT1')
    img=Image.new('RGBA',(2048,2048),(255,255,255,0))
    draw=ImageDraw.Draw(img)
    draw.rectangle((0,0,14,14),fill='white')
    x=22;y=5;line=0
    fontdir=Path('/usr/share/fonts/truetype/noto')
    for weight,pixels in [('SemiBold',58),('ExtraBold',64),('CondensedBlackItalic',132),('BlackItalic',109)]:
        font=ImageFont.truetype(str(fontdir/('NotoSansDisplay-'+weight+'.ttf')),pixels)
        cap=-font.getbbox('H',anchor='ls')[1]
        for i in range(32,128):
            char=chr(i) if i<127 else '©'
            l,t,r,b=font.getbbox(char,anchor='ls')
            l-=4;t-=4;r+=4;b+=4
            width=r-l;height=b-t
            if x+width>=2044:
                y+=line+5;x=4;line=0
            if y+height>2047:raise RuntimeError(f'Atlas overflow at {i}, {weight}')
            draw.text((x-l,y-t),char,font=font,fill='white',anchor='ls')
            out.put('7f',x,y,width,height,l/cap,1+t/cap,font.getlength(char)/cap)
            x+=width+4
            line=max(line,height)
        out.put('f',float(cap))
    out.close()
    print('Occupied rows',y+line)
    img.save(RAW/'Interface/T_Dials.png')
if __name__=='__main__':
    build()
    interface()
