"""Rebuild the illustrated player guide with the game's own screenshots and atlas.

Optional Linux authoring dependencies: python3-cairo, python3-gi-cairo,
gir1.2-pango-1.0, python3-pil and the Noto Sans Display font family.
Install poppler-utils to also export the full regional map as a PNG.
"""
from io import BytesIO
from math import pi
from pathlib import Path
import shutil
import subprocess
import cairo
import gi
from PIL import Image
gi.require_version('Pango','1.0')
gi.require_version('PangoCairo','1.0')
from gi.repository import Pango, PangoCairo

ROOT=Path(__file__).resolve().parents[1]
MEDIA=ROOT/'Docs/Media'
WIDTH,HEIGHT=1152,768
NAVY='#061a29'
DEEP='#031320'
PAPER='#f6f8f4'
GOLD='#ffd445'
AQUA='#60dfca'
INK='#0b2738'
BLUE='#155269'
GREY='#3b5663'
SKY='#b6ccd2'
RULE='#c7d6d8'
CHART='#163347'
HEAD='Noto Sans Display Condensed Black Italic'
STRONG='Noto Sans Display Bold'
REG='Noto Sans Display'
HEAVY='Noto Sans Display Black'
TABS=('First drive','City map','Waterfront','Activities','Controls','Nora & pins','Missions','Islands')
def rgb(hexa):return tuple(int(hexa[i:i+2],16)/255 for i in (1,3,5))

class Guide:
    def __init__(self,destination):
        self.surface=cairo.PDFSurface(str(destination),WIDTH,HEIGHT)
        self.ctx=cairo.Context(self.surface)
        for prop,value in [(cairo.PDF_METADATA_TITLE,'Tideline  /  Player guide'),
                           (cairo.PDF_METADATA_SUBJECT,'Abu Dhabi Islands with Abdeljalil and Nora'),
                           (cairo.PDF_METADATA_AUTHOR,'Tideline')]:
            self.surface.set_metadata(prop,value)
        self.images={}

    def box(self,x,y,w,h,c):
        g=self.ctx;g.set_source_rgb(*rgb(c));g.rectangle(x,y,w,h);g.fill()

    def line(self,x,y,xx,yy,color=RULE,weight=1):
        g=self.ctx;g.set_source_rgb(*rgb(color));g.set_line_width(weight)
        g.move_to(x,y);g.line_to(xx,yy);g.stroke()

    def circle(self,x,y,r,color):
        g=self.ctx;g.set_source_rgb(*rgb(color));g.arc(x,y,r,0,pi*2);g.fill()

    def text(self,txt,x,y,size,font=REG,color=INK,*,width=None,limit=None,align='left',spacing=0,max_height=None):
        g=self.ctx
        layout=PangoCairo.create_layout(g)
        desc=Pango.FontDescription.from_string(font)
        desc.set_absolute_size(size*Pango.SCALE)
        layout.set_font_description(desc)
        layout.set_text(str(txt),-1)
        if width:
            layout.set_width(int(width*Pango.SCALE))
            layout.set_wrap(Pango.WrapMode.WORD_CHAR)
        if spacing:
            attrs=Pango.AttrList()
            attrs.insert(Pango.attr_letter_spacing_new(round(spacing*Pango.SCALE)))
            layout.set_attributes(attrs)
        w,h=layout.get_pixel_size()
        if limit and w>limit:raise ValueError(f'Too wide at {w} of {limit} for {txt}')
        if max_height and h>max_height:raise ValueError(f'Too tall at {h} of {max_height} for {txt}')
        if align=='right':x-=w
        if align=='center':x-=w*.5
        if x<0 or x+w>WIDTH+1 or y+h>HEIGHT+1:raise ValueError(f'Off page {x},{y},{w},{h} for {txt}')
        g.move_to(x,y);g.set_source_rgb(*rgb(color));PangoCairo.show_layout(g,layout)
        return h

    def photo(self,path,x,y,w,h,*,focus=.5):
        g=self.ctx
        if path not in self.images:
            with Image.open(path) as im:
                source=BytesIO()
                if im.width>2048:im.thumbnail((1700,1700),Image.Resampling.LANCZOS)
                im.convert('RGB').save(source,format='PNG')
            source.seek(0)
            image=cairo.ImageSurface.create_from_png(source)
            if path.suffix=='.jpg':image.set_mime_data('image/jpeg',path.read_bytes())
            self.images[path]=image
        image=self.images[path]
        iw,ih=image.get_width(),image.get_height()
        scale=max(w/iw,h/ih)
        g.save();g.rectangle(x,y,w,h);g.clip()
        g.translate(x+(w-iw*scale)*.5,y+(h-ih*scale)*focus);g.scale(scale,scale)
        g.set_source_surface(image);g.paint();g.restore()

    def tab(self,page,dark=False):
        g=self.ctx
        self.surface.set_page_label(TABS[page-1])
        self.surface.add_outline(cairo.PDF_OUTLINE_ROOT,TABS[page-1],f'page={page}',0)
        self.box(0,0,WIDTH,HEIGHT,NAVY if dark else PAPER)
        self.box(0,0,WIDTH,68,DEEP)
        for i,length in enumerate((33,22,12)):
            x=55-2*i;y=23+8*i
            g.move_to(x,y);g.rel_line_to(length,0);g.rel_line_to(-2,5);g.rel_line_to(-length,0)
            g.close_path();g.set_source_rgb(*rgb(GOLD));g.fill()
        self.text('TIDELINE',101,12,31,HEAD,PAPER)
        self.text('PLAYER GUIDE',247,24,13,STRONG,SKY,spacing=2)
        for i,label in enumerate(TABS):
            xx=379+i*95
            g.tag_begin(cairo.TAG_LINK,f'page={i+1} rect=[{xx} 4 94 61]')
            self.text(label.upper(),xx+47,23,12,HEAVY,GOLD if page==i+1 else SKY,align='center',spacing=.40,limit=92)
            g.tag_end(cairo.TAG_LINK)
            if i+1==page:self.box(xx+9,63,76,5,GOLD)
        self.box(0,711,WIDTH,57,DEEP)
        self.text('ABU DHABI  /  ISLANDS',53,729,13,HEAVY,GOLD,spacing=1.3)
        g.tag_begin(cairo.TAG_LINK,"uri='https://www.openstreetmap.org/copyright'")
        self.text('Map data © OpenStreetMap contributors   ·   openstreetmap.org/copyright',WIDTH*.5,729,13,REG,SKY,align='center')
        g.tag_end(cairo.TAG_LINK)
        self.text(f'0{page}    /    0{len(TABS)}',1098,727,16,HEAVY,PAPER,align='right')

    def marker(self,x,y,n,highlight=False):
        self.circle(x,y,16.7,DEEP)
        self.circle(x,y,13.5,GOLD if highlight else PAPER)
        self.text(f'{n:02}',x,y-9.6,14,HEAVY,DEEP,align='center')

    def first(self):
        self.tab(1)
        g=self.ctx
        self.box(0,68,WIDTH,335,NAVY)
        self.photo(MEDIA/'Unreal-Driver.jpg',448,68,704,335,focus=.81)
        grad=cairo.LinearGradient(443,0,605,0)
        grad.add_color_stop_rgba(0,*rgb(NAVY),1)
        grad.add_color_stop_rgba(1,*rgb(NAVY),0)
        g.rectangle(443,68,162,335);g.set_source(grad);g.fill()
        self.text('ABU DHABI     /     FREE ROAM',55,108,15,HEAVY,GOLD,spacing=2)
        self.text('YOUR FIRST',49,128,72,HEAD,PAPER,limit=423)
        self.text('DRIVE',49,200,72,HEAD,PAPER)
        self.text('Join Abdeljalil on Al Maryah Boulevard.\nChoose Show companion to bring Nora along.',54,309,19,REG,SKY,limit=428)
        for i,(heading,body) in enumerate((
            ('Walk to a car','Choose Free roam and press Enter. Move with WASD, hold Shift to run, and press Space to jump. Walk up to either door of a stopped car.'),
            ('Get behind the wheel','When the car name appears, press F or E. Use W to accelerate, A and D to steer, and V to change the view. Press N to toggle the radio.'),
            ('Park and get out','Hold S to brake. Keep holding it to reverse. Stop beside a clear patch of pavement, release S and press F to get out. Space is the handbrake.'))):
            x=54+i*361
            self.text(f'0{i+1}',x,433,18,HEAD,BLUE)
            self.line(x+33,447,x+313,447)
            self.text(heading,x,463,25,HEAVY,INK,limit=321)
            self.text(body,x,509,17.3,REG,GREY,width=317,max_height=135)
        self.box(54,649,1043,44,'#e1ecea')
        self.box(54,649,5,44,BLUE)
        self.text('STUCK?',75,660,15,HEAVY,BLUE,spacing=1)
        self.text('Press R to recover. Your garage, records, settings and last visited area save automatically.',167,659,16,STRONG,INK,limit=912)
        g.show_page()

    def islands(self):
        self.tab(2,True)
        self.box(0,68,655,643,CHART)
        self.photo(ROOT/'Raw/Interface/T_Chart.png',15,77,624,624)
        # The 7.8 km atlas shares its projection with the HUD. Leader lines
        # spread the markers out around the two clusters of interior stops.
        rows=(
            ('ADGM Promenade',-105,98,206,383),('Water Garden',-54,0,202,330),
            ('Upper Plaza',29,-46,230,296),('The Galleria',153.6,0,346,307),
            ('Active Park',91,-361.5,282,265),('Al Maryah Blvd',140.06,188.62,297,421),
            ('Gate District',2041,701,513,407),('Shams Boutik',1985.14,434.78,389,344),
            ('Mangrove Place',2123.84,263.60,505,343),('Central Park',1801,-461,432,253),
            ('Al Fay Park',1818,863,446,476),('Al Reem Street',1224,701,368,457),
            ('Marsa Mina',-1223,-2995,144,60),('42 Abu Dhabi',-2271,-1831,64,233),
            ('42 Computer Hall',-2287,-1845,38,186),('Mina Fish Market',-1393,-1273,173,279),
            ('Cruise Terminal',-1103,-3000,232,78),('421 Arts Campus',-2036,-1622,152,198),
            ('42 Auditorium',-2313,-1878,69,143),('42 Cafe',-2300,-1839,115,153))
        for i,(_,xx,yy,dx,dy) in enumerate(rows):
            x=15+(xx+3450)*.08;y=77+(yy+4300)*.08
            color=GOLD if i==5 else PAPER
            self.line(x,y,15+dx,77+dy,DEEP,4)
            self.line(x,y,15+dx,77+dy,color,1.35)
            self.circle(x,y,4.2,DEEP);self.circle(x,y,2.7,color)
            self.marker(15+dx,77+dy,i+1,i==5)
        self.text('MINA ZAYED',278,157,16,HEAVY,PAPER,spacing=1.8)
        self.text('AL MARYAH',183,545,15,HEAVY,PAPER,spacing=1.8)
        self.text('AL REEM',411,587,17,HEAVY,PAPER,spacing=2)
        self.text('N',592,104,16,HEAVY,PAPER,align='center')
        g=self.ctx;g.move_to(592,131);g.line_to(582,163);g.line_to(592,156);g.line_to(602,163)
        g.close_path();g.set_source_rgb(*rgb(GOLD));g.fill()
        self.line(55,613,135,613,PAPER,2)
        for x in (55,95,135):self.line(x,607,x,618,PAPER,2)
        self.text('0',53,621,13,STRONG,PAPER);self.text('1 km',135,621,13,STRONG,PAPER,align='right')
        self.text('For use in Tideline only. Roads and entrances are adapted for play.',55,666,14,REG,SKY)
        x=682
        self.text('FAST TRAVEL    /    GPS',x,93,14,HEAVY,GOLD,spacing=2)
        self.text('WATERFRONT MAP',x-3,113,43,HEAD,PAPER,limit=440)
        self.text('Press M. Switch tabs with A and D. Choose a stop with W and S, then press Enter to arrive on foot.',x,185,17,REG,SKY,width=430,max_height=78)
        for i,row in enumerate(rows):
            col=i//12;xx=x+col*227;yy=292+i%12*26
            if i in (0,12):self.text(('CITY','MINA')[col],xx,261,14,HEAVY,AQUA,spacing=1.6)
            self.text(f'{i+1:02}',xx,yy,14,HEAVY,GOLD if i==5 else SKY)
            self.text(row[0],xx+29,yy-1,16,STRONG,GOLD if i==5 else PAPER,limit=193)
        self.text('06 is the first drive on',x+227,526,15,REG,SKY)
        self.text('Al Maryah Boulevard.',x+227,548,15,STRONG,GOLD)
        self.line(x,610,1100,610,'#35556b')
        self.text('Choose one of 34 GPS stops. Press F to pin it and follow the road arrows from your car.',x,631,17,REG,SKY,width=430,max_height=73)
        g.show_page()

    def waterfront(self):
        self.tab(3)
        self.box(0,68,WIDTH,302,NAVY)
        self.photo(MEDIA/'Waterfront-Campus.jpg',0,68,579,302)
        self.photo(MEDIA/'Waterfront-Marsa.jpg',583,68,569,302)
        for i,(badge,title,body,tip) in enumerate((
            ('KEYS  6   /   7', 'Inside 42 Abu Dhabi',
             'Press 6 at the title screen or in free roam. Walk through the glass doors and past reception. Press 7 for the computer hall. The Mina tab also lists the auditorium and café.',
             'Try Through 42 in Time trials.'),
            ('KEYS  8   /   9   /   0', 'Along the harbour',
             'Press 8 for Mina Fish Market, 9 for Marsa Mina or 0 for the cruise terminal. To visit 421 Arts Campus, open M and select it on the Mina tab.',
             'Drive Harbour Run from 42 to Marsa Mina.'),
            ('UNREAL ENGINE', 'Waterfront tours',
             'Choose Waterfront tours on the title screen. Press Z to travel from Al Reem to 42 or O for a campus tour. Hold C for the campus plan or H for the controls.',
             'Press Esc to return to the title screen.'))):
            x=54+i*359
            self.text(badge,x,399,14,HEAVY,BLUE,spacing=1.8)
            self.text(title,x,430,25,HEAVY,INK,limit=325)
            self.text(body,x,481,17.3,REG,GREY,width=318,max_height=163)
            self.line(x,650,x+317,650)
            self.text(tip,x,661,15,STRONG,BLUE,limit=320)
        self.ctx.show_page()

    def activities(self):
        self.tab(4)
        g=self.ctx
        self.box(0,68,WIDTH,340,NAVY)
        self.photo(MEDIA/'Unreal-Air.jpg',0,68,592,340)
        x=632
        self.text('GARAGE      /      FREE ROAM',x,100,14,HEAVY,GOLD,spacing=1.8)
        self.text('FLY ABOVE THE BAY',x-3,121,46,HEAD,PAPER,limit=477)
        self.text('Press G to browse the 14 cars. Choose the Falak Aero or Saqr Air with Enter. If you arrive on foot, press F to get in and add it to your garage.',x,199,18,REG,PAPER,width=463,max_height=93)
        self.text('On a clear road, slow down and press T. Hold Shift to climb or Ctrl to descend. Hold Space to hover. Find level ground and press T again to land.',x,297,18,REG,SKY,width=464,max_height=101)
        for i,(key,heading,paragraph,note) in enumerate((
            ('TAB     /     TIME TRIALS','Beat the clock','Start with Bridge Sprint. Drive through the gates and use the red arrows to anticipate bends. Prefer to race on foot? Try Garden Dash in Al Fay Park.','Press R to return to your last gate.'),
            ('J     /     COURIER JOBS','Make a delivery','Pick Morning edition. Walk to the yellow parcel, get into a car and follow the route to Market Street. Stop in the ring until it turns green. Get out and run to the marker.','Finish in 31 seconds for express delivery.'))):
            xx=54+i*541
            self.text(key,xx,442,14,HEAVY,BLUE,spacing=1.75)
            self.text(heading,xx-1,471,28,HEAVY,INK,limit=490)
            self.text(paragraph,xx,526,18,REG,GREY,width=484,max_height=109)
            self.line(xx,650,xx+484,650)
            self.text(note,xx,663,16,STRONG,BLUE,limit=490)
        g.show_page()

    def controls(self):
        self.tab(5)
        self.text('CONTROLS',51,91,49,HEAD,INK)
        self.text('Xbox-style controller',1099,113,17,STRONG,GREY,align='right')
        table1=[
            ('ON FOOT AND IN CARS',None,None),
            ('Walk or steer','W A S D','Left stick'),
            ('Run','Shift','Hold A'),
            ('Jump or handbrake','Space','X'),
            ('Enter or exit a car','F or E','Y'),
            ('Accelerate or brake','W or S','RT or LT'),
            ('Take off or land','T','RB in air cars'),
            ('Climb or descend','Shift or Ctrl','A or B in flight'),
            ('Brake in flight','Space','X'),
            ('Horn','H','Right stick click'),
            ('Wave or headlights','B or L','D-pad left'),
            ('Radio','N','D-pad up'),
            ('Recover','R','D-pad down'),
            ('Guard and strafe','Right mouse','LT'),
            ('Punch or combo','Left click / K','RT'),
            ('Kick','X','B')]
        table2=[
            ('CAMERA AND MENUS',None,None),
            ('Orbit camera','Mouse','Right stick'),
            ('Look back','Q','B in road cars'),
            ('Change view','V','Left stick click'),
            ('Photo mode','F2','LB'),
            ('Save a photo','F12','X in photo mode'),
            ('Zoom in photo mode','Mouse wheel','LT or RT'),
            ('Map','M','View'),
            ('Time trials','Tab','Pause menu'),
            ('Garage or jobs','G or J','Pause menu'),
            ('Pause or resume','Esc or P','Menu'),
            ('Select or go back','Enter or Esc','A or B'),
            ('Navigate menus','W A S D','D-pad'),
            ('Fullscreen','F11','Use keyboard'),
            ('Switch song','[   or   ]','D-pad right'),
            ('Time of day','Y','Settings')]
        for column,rows in enumerate((table1,table2)):
            xx=54+534*column
            self.box(xx,181,508,37,NAVY)
            for i,(action,keys,pad) in enumerate(rows):
                yy=189+29*i
                if not i:
                    for dx,txt in [(12,action),(226,'KEYS / MOUSE'),(357,'CONTROLLER')]:
                        self.text(txt,xx+dx,yy,13,HEAVY,GOLD if dx==12 else PAPER,spacing=.75,limit=204)
                else:
                    self.text(action,xx+12,yy,16,STRONG,INK,limit=204)
                    self.text(keys,xx+226,yy,16,STRONG,BLUE,limit=126)
                    self.text(pad,xx+357,yy,16,REG,GREY,limit=147)
                    self.line(xx,yy+25,xx+508,yy+25)
        self.text('TIP',54,670,15,HEAVY,BLUE,spacing=1.35)
        self.text('Press C to centre the camera. Use Y to try sunrise, day, midday, sunset or night, then F2 for photo mode.',104,669,16,REG,INK,limit=992)
        self.ctx.show_page()

    def companion(self):
        self.tab(6)
        self.text('PIN POINT & NORA',51,85,47,HEAD,INK)
        self.text('Open either option from the title screen or the pause menu.',1098,108,18,STRONG,GREY,align='right')
        columns=[
            ('Unreal-pin-point.jpg','Teleport to a location',
             'Choose Pin Point. Click a place name or a clear spot on the map. For a free pin, press F, move with WASD and zoom with the wheel or [ and ]. Press Enter to travel. On a controller, use Y, the left stick, LB or RB, then A.',
             'A red pin means you need to pick another spot.'),
            ('Unreal-passenger.jpg','Bring Nora along',
             'Select Show companion to turn Nora on or off. She follows as you walk or run. Approach a stopped car and press F to get in. Nora walks to the other door and takes her seat. When you get out, she joins you on foot.',
             'Your choice is saved, even if you change it during a drive.')]
        for i,(image,heading,body,tip) in enumerate(columns):
            x=54+538*i
            self.photo(MEDIA/image,x,163,506,285)
            self.text(heading,x,459,26,HEAVY,INK,limit=506)
            self.text(body,x,503,17.5,REG,GREY,width=504,max_height=131)
            self.line(x,642,x+505,642)
            self.text(tip,x,657,16,STRONG,BLUE,limit=506)
        self.ctx.show_page()

    def missions(self):
        self.tab(7)
        self.text('MARINA CIRCUIT TOURNAMENT',51,85,47,HEAD,INK,limit=716)
        self.text('YAS ISLAND     /     5.281 KM     /     16 TURNS',1098,108,15,HEAVY,BLUE,align='right',spacing=.75)
        self.photo(MEDIA/'Marina-Formula.jpg',54,158,506,285)
        self.photo(MEDIA/'Marina-Pass.jpg',592,158,506,285)
        self.text('Choose your Formula car',53,453,25,HEAVY,INK)
        self.text('Open Missions from the title or pause menu. Select Choose Formula. '
                  'Pick Barq 07 for speed, Sahil 22 for grip or Najm 41 for acceleration. '
                  'Press Enter or click Join tournament. Your car stays with you through all three rounds.',
                  54,495,17.5,REG,GREY,width=506,max_height=126)
        self.text('Race seven other drivers',591,453,25,HEAVY,INK)
        self.text('Hold W until the red lights go out and keep accelerating. '
                  'Steer with A and D. Brake with S to recover boost and hold Shift to use it. '
                  'F toggles assist, V changes the camera and M opens the circuit map. Press R to reset.',
                  592,495,17.5,REG,GREY,width=506,max_height=126)
        self.box(54,621,1044,73,NAVY)
        self.text('01    SPRINT     /     1 LAP',74,632,15,HEAVY,AQUA,spacing=1)
        self.text('02    REVERSE GRID     /     1 LAP',383,632,15,HEAVY,AQUA,spacing=1)
        self.text('03    GRAND FINAL     /     2 LAPS',773,632,15,HEAVY,AQUA,spacing=1)
        self.text('The most points win. The latest finish breaks a tie. Choose Missions to resume from the next grid.',74,661,16,STRONG,PAPER,limit=1000)
        self.ctx.show_page()

    def region(self):
        self.tab(8)
        g=self.ctx
        self.photo(ROOT/'Raw/Interface/T_Islands.png',0,68,WIDTH,398)
        self.text('ISLAND ROUTES',47,80,43,HEAD,PAPER)
        self.text('36 more stops on three lists',51,136,16,STRONG,AQUA)
        # The sheet is centred at game Y = -1920 m, at 32 m per point.
        labels=[
            ('Waterfront',141,189,90,346),('Saadiyat',786,-3602,202,176),
            ('NYU Abu Dhabi',4268,-2957,346,268),('Channel crossing',9217,-5867,520,107),
            ('Parks',22260,-666,750,215),('Yas Marina Circuit',22201,1006,703,375),
            ('Airport parking',29381,1751,983,418)]
        for name,x,y,lx,ly in labels:
            px=144+x/32
            py=327+y/32
            w=round(len(name)*8.9)+33
            self.line(px,py,lx,ly,GOLD,1.45)
            self.circle(px,py,7,DEEP);self.circle(px,py,4.3,GOLD)
            self.box(lx-w/2,ly-15,w,30,DEEP)
            self.text(name,lx,ly-11,15,STRONG,PAPER,align='center',limit=w-10)
        self.line(50,422,206.25,422,SKY,2)
        for x in (50,128.125,206.25):self.line(x,416,x,427,SKY,2)
        self.text('0',49,428,13,STRONG,SKY)
        self.text('5 km',206,428,13,STRONG,SKY,align='right')
        entries=[
            ('Saadiyat','Start at Louvre Abu Dhabi or visit the Dome court. Try NYU Abu Dhabi and Hidd coastal lane, then head east across the channels.'),
            ('Yas + Airport','Run up the Marina footbridge with Nora. Choose Airport parking for a car. The airport area includes approach roads and parking only.'),
            ('Parks','Visit One Ocean, Fountain avenue or Matamir overlook. The minimap shows paths and stairs. For an upper floor, choose a named stop.')]
        for i,(head,body) in enumerate(entries):
            x=52+i*363
            self.text(head,x,482,25,HEAVY,INK)
            self.text(body,x,523,16.7,REG,GREY,width=325,max_height=118)
        self.box(52,650,1047,45,'#e1ecea')
        self.box(52,650,5,45,BLUE)
        self.text('Choose Pin Point to teleport. Press M and then F to drive to a stop. Walk the last stretch to indoor destinations.',
                  73,661,16,STRONG,BLUE,limit=1007)
        g.show_page()

def write():
    final=ROOT/'Docs/Tideline-Guide.pdf'
    pending=final.with_suffix('.pdf.part')
    guide=Guide(pending)
    try:
        guide.first()
        guide.islands()
        guide.waterfront()
        guide.activities()
        guide.controls()
        guide.companion()
        guide.missions()
        guide.region()
        guide.surface.finish()
        pending.replace(final)
        print(final)
        if shutil.which('pdftoppm'):
            map_path=final.parent/'Map/Regional'
            map_path.parent.mkdir(exist_ok=True)
            subprocess.run(['pdftoppm','-png','-singlefile','-f',str(len(TABS)),
                            '-scale-to','2304',final,map_path],check=True)
            print(map_path.with_suffix('.png'))
    finally:
        pending.unlink(missing_ok=True)

if __name__=='__main__':write()
