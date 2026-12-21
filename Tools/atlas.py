"""Paint the western detail sheet and the regional sheet from the collision meshes.
The map transform is shared with chartView and Hud::chart in the simulation.
"""
from collections import defaultdict
import cv2
import numpy as np
from PIL import Image
from assets import RAW,WORK
import districts
from ground import solids

WEST=(-3450,-4300,7800,7800,4096,4096)
REGION=(-4608,-12288,36864,20736,8192,4608)
COLORS={
    'water':'163447','land':'364f5b','park':'22605b','trees':'28615e','open':'436573',
    'block':'1c3744','border':'4c6a78','parking':'536d7a','trail':'66858c',
    'lane':'91abb3','bridge':'acc6c9','circuit':'dbba79','walk':'8ca3a6','pool':'165165'
}
def rgb(key):
    return tuple(bytes.fromhex(COLORS[key]))

def layers(layout):
    polys=defaultdict(list)
    for code,name,r,t,slots in solids(layout):
        a=np.cross(t[:,2]-t[:,0],t[:,1]-t[:,0])
        keep=(a[:,2]>.015)&(a[:,2]**2>.4*(a*a).sum(1))
        if not keep.any():continue
        faces=t[keep]
        mats=np.asarray(r['materials'])[slots[keep]]
        z=faces[:,:,2].mean(1)
        points=faces[:,:,:2].copy()
        if code.startswith('Land'):polys['land'].append(points)
        elif code.startswith('Homes'):polys['block'].append(points)
        elif code.startswith('Roads'):
            part=name.split('_')[1]
            if part=='Bridges':polys['bridge'].append(points[mats=='Road'])
            else:polys['lane' if part=='Asphalt' else 'trail'].append(points)
        elif code.startswith('Parking') or code=='YasMallDecks':polys['parking'].append(points)
        elif code=='CircuitWalks':polys['walk'].append(points)
        elif code=='CircuitTrack':
            if name.endswith('Surface'):polys['circuit'].append(points[np.isin(mats,('Road','Tarmac'))])
            elif 'Apron' in name:polys['parking'].append(points)
        else:
            green=mats=='Lawn'
            water=np.isin(mats,('Pool','Lagoon','DeepReef'))
            high=(z>5.3)&~green&~water
            polys['open'].append(points[~green&~water&~high])
            polys['park'].append(points[green])
            polys['pool'].append(points[water])
            polys['block'].append(points[high])
    return {k:np.concatenate(parts) for k,parts in polys.items()}

def paint(layout):
    polys=layers(layout)
    trees=np.array([[p[0],-p[1]] for section in layout['placements'].values()
           for key,items in section['instances'].items() if key in
           ('Palm','Ghaf','DatePalm','FanPalm','Sidr','Mangrove','DesertGhaf','Olive') for p in items])
    west=np.asarray(Image.open(WORK/'Waterfront.png').convert('RGB'))
    for name,geometry,scale in [('Chart',WEST,2),('Islands',REGION,2)]:
        x,y,w,h,cols,rows=geometry
        factor=cols*scale/w
        assert factor==rows*scale/h
        print('Painting',name,cols,rows)
        sheet=np.empty((rows*scale,cols*scale,3),'u1')
        sheet[:]=rgb('water')
        def to_pixels(arr):
            return np.rint((arr-[x,y])*factor).astype('i4')
        def fill(key,mask=None):
            points=polys[key]
            left,top=points.min(1).T
            right,bottom=points.max(1).T
            inside=(right>=x)&(left<=x+w)&(bottom>=y)&(top<=y+h)
            target=mask if mask is not None else sheet
            color=255 if mask is not None else rgb(key)
            for tri in to_pixels(points[inside]):
                cv2.fillConvexPoly(target,tri,color)
        fill('land')
        # Composite the original west sheet without copying its ocean over
        # new land on Saadiyat. This also preserves its higher street detail.
        sx,sy=to_pixels(np.array(WEST[:2]))
        length=round(WEST[2]*factor)
        layer=cv2.resize(west,(length,length),interpolation=cv2.INTER_AREA if length<=4096 else cv2.INTER_LINEAR)
        target=sheet[sy:sy+length,sx:sx+length]
        cv2.copyTo(layer,cv2.bitwise_not(cv2.inRange(layer,(19,49,68),(25,55,74))),target)
        del layer
        for key in ('open','park'):fill(key)
        for p in to_pixels(trees):
            cv2.circle(sheet,p,max(1,round(factor*4.7)),rgb('trees'),-1)
        fill('parking')
        blocks=np.zeros(sheet.shape[:2],'u1')
        fill('block',blocks)
        cv2.drawContours(sheet,cv2.findContours(blocks,cv2.RETR_LIST,cv2.CHAIN_APPROX_SIMPLE)[0],-1,rgb('border'),scale+1)
        sheet[blocks>0]=rgb('block')
        del blocks
        for key in ('pool','trail','lane','bridge','circuit','walk'):fill(key)
        image=Image.fromarray(cv2.resize(sheet,(cols,rows),interpolation=cv2.INTER_AREA))
        del sheet
        image.save(RAW/'Interface'/('T_'+name+'.png'))
        image.thumbnail((1500,1024),Image.Resampling.LANCZOS)
        image.save(WORK/(name.lower()+'.png'))

if __name__=='__main__':paint(districts.read(districts.LAYOUT))
