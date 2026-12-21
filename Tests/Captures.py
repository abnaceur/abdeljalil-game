"""Check Unreal tour or OpenGL verification captures and make a review sheet."""
from pathlib import Path
import argparse
import hashlib
from PIL import Image, ImageDraw, ImageStat, ImageChops

def check_title(image):
    def pixels(area):
        if hasattr(area,'get_flattened_data'):return area.get_flattened_data()
        return area.getdata()
    preview=image.convert('RGB').resize((320,180),Image.Resampling.LANCZOS)
    # These regions of the default 16:9 title contain italic lettering and
    # the orange launch car. Missing alpha or an unfinished pipeline used
    # to leave an opaque rectangle or a sky-only backdrop respectively.
    text=preview.crop((20,29,109,50))
    light=sum(min(rgb)>145 for rgb in pixels(text))/(text.width*text.height)
    assert .23<light<.87,f'Title lettering coverage is {light:.1%}'
    area=preview.crop((153,82,306,130))
    orange=sum(r>g*1.4 and r>b*1.3 and r>54 for r,g,b in pixels(area))/(area.width*area.height)
    assert orange>.04,f'The title car is missing ({orange:.1%} visible)'

def validate(directory,sheet):
    islands=['saadiyat-map','louvre','zayed','nyu','yas-circuit','marina-bridge','marina-hotel','yas-mall',
             'parking-p2','ferrari-world','one-ocean','fountain-avenue','waterworld','airport','airport-car','islands-gps',
             'polar-sky','marina-dusk','yas-night','indoor-map',
             'missions','marina-series','formula-barq','formula-sahil','formula-najm',
             'starting-grid','overtake','race-camera','circuit-map','sprint-results',
             'reverse-grid','final-lap','championship','marina-return']
    paths=sorted(directory.glob('*.png'))
    gl=not paths and (directory/'title.ppm').is_file()
    if gl:
        paths=[directory/'title.ppm']+sorted(p for p in directory.glob('*.ppm') if p.stem!='title')
        if len(paths)!=54+len(islands):raise ValueError(f'Incomplete OpenGL capture, found {len(paths)} scenes')
    elif len(paths)!=63+len(islands):raise ValueError(f'Incomplete Unreal capture, found {len(paths)} scenes')
    if not gl and len(paths)>=32:
        expected=['luxury','barq','electric','saqr','falak-flight','air-view','mangrove','shams','galleria']
        assert [p.stem[3:] for p in paths[23:32]]==expected
    if not gl and len(paths)>=41:
        assert [p.stem[3:] for p in paths[32:41]]==['portrait','greeting','jab','block','kick','midday','sunrise','radio','collision']
    if not gl:
        assert [p.stem[3:] for p in paths[41:55]]==[
            'campus','school-door','lab','auditorium','cafe','market','arts','marsa','terminal',
            'mina-map','campus-gps','waterfront-trials','campus-drive','campus-run']
    nora=['nora-title','pin-point','free-pin','nora-walk','nora-wave','passenger','nora-drive','companion']
    if gl:assert set(nora+islands)<={p.stem for p in paths}
    else:assert [p.stem[3:] for p in paths[55:]]==nora+islands
    previews={}
    hashes=set()
    overview=Image.new('RGB',(4*320,((len(paths)+3)//4)*202),(7,22,32))
    draw=ImageDraw.Draw(overview)
    resolution=None
    for i,path in enumerate(paths):
        name=f'{i:02d}-{path.stem}' if gl else path.stem
        assert name.startswith(f'{i:02d}-'),name
        with Image.open(path) as frame:
            rgb=frame.convert('RGB')
        if not resolution:resolution=rgb.size
        assert rgb.size==resolution and min(resolution)>=240,name
        if i==0 and abs(rgb.width/rgb.height-16/9)<.01:check_title(rgb)
        small=rgb.resize((320,180),Image.Resampling.LANCZOS)
        luma=small.convert('L')
        stats=ImageStat.Stat(luma)
        data=hashlib.sha256(small.tobytes()).hexdigest()
        assert data not in hashes,'Duplicate frame '+name
        hashes.add(data)
        assert stats.stddev[0]>9 and 4<stats.mean[0]<247,'Flat or empty frame '+name
        x,y=(i%4)*320,(i//4)*202
        overview.paste(small,(x,y))
        draw.text((x+7,y+183),name,fill=(237,246,244))
        previews[name.split('-',1)[1]]=small
    pairs=[('planner','guidance')]
    pairs+=[('missions','marina-series'),('formula-barq','formula-sahil'),
            ('formula-sahil','formula-najm'),('starting-grid','overtake'),
            ('overtake','race-camera'),('sprint-results','championship'),('championship','marina-return')]
    if gl:
        pairs+=[('title','walk'),('walk','driving'),('driving','map'),('walk','jump'),
                ('door','driving'),('pickup','drop'),('sunset','night')]
    else:
        pairs+=[('title','foot'),('foot','drive'),('drive','map'),('run','jump'),
                ('door','driver'),('pickup','delivered'),('dusk','night')]
    pairs+=[('pin-point','free-pin'),('nora-walk','nora-wave'),('passenger','nora-drive'),
            ('nora-drive','companion'),('saadiyat-map','islands-gps'),('louvre','zayed'),
            ('yas-circuit','marina-bridge'),('airport','airport-car'),('marina-bridge','marina-dusk'),
            ('marina-hotel','yas-night'),('one-ocean','polar-sky'),('free-pin','indoor-map')]
    for a,b in pairs:
        diff=ImageChops.difference(previews[a],previews[b]).convert('L')
        assert ImageStat.Stat(diff).mean[0]>2.5,(a,b,'frames nearly identical')
    if sheet:
        sheet.parent.mkdir(parents=True,exist_ok=True)
        overview.save(sheet,quality=93)
    print(f'Validated {len(paths)} distinct scenes at {resolution[0]}x{resolution[1]}.')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder',type=Path)
    parser.add_argument('--sheet',type=Path)
    opt=parser.parse_args()
    validate(opt.folder,opt.sheet)
