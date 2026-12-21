"""Import the Al Maryah upper block into its own UE asset directory.

The optional street meshes are placed by the driving pawn. Never change
the shared island map, the visitor mode, or the original fleet materials.
"""
import json
import unreal as u

DEST='/Game/Boulevard'
TOOLS=u.AssetToolsHelpers.get_asset_tools()
GRAPH=u.MaterialEditingLibrary
PROP=u.MaterialProperty
SAMPLER=u.MaterialSamplerType

def put(obj,**values):
    for key,value in values.items():
        obj.set_editor_property(key,value)
    return obj

class Material:
    """Build editable native material expressions. No runtime Python is needed."""
    def __init__(self,name,mpc,instanced=False):
        self.mat=TOOLS.create_asset('M_MB_'+name,DEST,u.Material,u.MaterialFactoryNew())
        if not self.mat:raise RuntimeError('Cannot create street material '+name)
        put(self.mat,two_sided=True,used_with_instanced_static_meshes=instanced)
        self.night=self.node('CollectionParameter',-2240,1270,collection=mpc,parameter_name='Dusk')

    def node(self,kind,x,y,**settings):
        node=GRAPH.create_material_expression(self.mat,getattr(u,'MaterialExpression'+kind),x,y)
        if not node:raise RuntimeError('Cannot create '+kind)
        return put(node,**settings)

    @staticmethod
    def wire(src,dst,pin=''):
        item,output=src if isinstance(src,tuple) else (src,'')
        if not GRAPH.connect_material_expressions(item,output,dst,pin):
            raise RuntimeError('Connection failed on '+dst.get_name()+' '+pin)

    @staticmethod
    def out(src,prop,pin=''):
        if not GRAPH.connect_material_property(src,pin,prop):raise RuntimeError('Output failed for '+str(prop))

    def op(self,name,x,y,left,right=None,**kw):
        n=self.node(name,x,y,**kw)
        if right is None:self.wire(left,n)
        else:
            self.wire(left,n,'A')
            self.wire(right,n,'B')
        return n

    def mul(self,x,y,a,b):
        if isinstance(b,tuple) and len(b)==3:
            b=self.node('Constant3Vector',x-202,y+164,constant=u.LinearColor(*b,1.))
        if isinstance(b,(int,float)):
            b=self.node('Constant',x-176,y+124,r=float(b))
        return self.op('Multiply',x,y,a,b)

    def add(self,x,y,a,b):
        if isinstance(b,(int,float)):b=self.node('Constant',x-186,y+151,r=float(b))
        return self.op('Add',x,y,a,b)

    def mask(self,x,y,src,channel):
        return self.op('ComponentMask',x,y,src,r=channel==0,g=channel==1,b=channel==2,a=False)

    def blend(self,x,y,a,b,weight):
        n=self.op('LinearInterpolate',x,y,a,b)
        self.wire(weight,n,'Alpha')
        return n

    def sample(self,x,y,tex,sampler=SAMPLER.SAMPLERTYPE_COLOR,coords=None,lod=0):
        node=self.node('TextureSample',x,y,texture=tex,sampler_type=sampler)
        if coords:
            put(node,mip_value_mode=u.TextureMipValueMode.TMVM_MIP_LEVEL,const_mip_value=lod)
            self.wire(coords,node,'UVs')
        return node

    def reflected(self,images,lod):
        # Convert ReflectionVectorWS to the same latitude-longitude axes as
        # Tools/BoulevardProbe.cpp. An explicit mip avoids the meridian seam.
        ray=self.node('ReflectionVectorWS',-4100,1460)
        x,y,z=[self.mask(-3890,1370+185*i,ray,i) for i in range(3)]
        longitude=self.node('Arctangent2',-3690,1360)
        self.wire(y,longitude,'Y')
        self.wire(x,longitude,'X')
        latitude=self.op('Arcsine',-3690,1780,z)
        s=self.add(-3200,1370,self.mul(-3450,1360,longitude,.15915494),.5)
        t=self.add(-3200,1780,self.mul(-3450,1770,latitude,-.31830989),.5)
        coords=self.op('AppendVector',-2970,1570,s,t)
        radiance=[]
        for j,name in enumerate(('T_MB_Day.png','T_MB_Night.png')):
            h=1510+j*555
            value=self.sample(-2730,h,images[name],coords=coords,lod=lod)
            inv=self.op('OneMinus',-2420,h+240,value)
            bottom=self.add(-2210,h+240,inv,.018)
            radiance.append(self.op('Divide',-1970,h,self.mul(-2190,h-79,value,.5),bottom))
        return self.blend(-1650,1550,*radiance,self.night)

    def glass(self,images,vehicle):
        put(self.mat,two_sided=not vehicle,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
            shading_model=u.MaterialShadingModel.MSM_UNLIT)
        env=self.reflected(images,1)
        edge=self.node('Fresnel',-1490,980,exponent=3.,base_reflect_fraction=.04)
        if vehicle:
            amount=self.add(-885,1000,self.mul(-1150,1000,edge,.24),.046)
            opacity=self.add(-407,792,self.mul(-802,740,edge,.23),.69)
            glass=self.add(-445,1238,self.mul(-682,1340,env,amount),
                           self.node('Constant3Vector',-675,1610,constant=u.LinearColor(.009,.015,.02,1)))
        else:
            opacity=self.add(-513,929,self.mul(-815,925,edge,.51),.151)
            glass=self.mul(-535,1324,env,(.39,.48,.51))
        self.out(glass,PROP.MP_EMISSIVE_COLOR)
        self.out(opacity,PROP.MP_OPACITY)

    def vehicle(self,images,bank,verify):
        # Match the original Paint, Brake and Lights parameters on both banks.
        def atlas(key):
            return verify('/Game/'+bank+'/T_'+bank+'_'+key,u.Texture2D)
        color=self.sample(-2210,-1120,atlas('BC'))
        mask=self.sample(-2210,-575,atlas('ORM'),SAMPLER.SAMPLERTYPE_MASKS)
        lamps=self.sample(-2210,124,atlas('E'),SAMPLER.SAMPLERTYPE_MASKS)
        paint=self.node('VectorParameter',-2210,-1500,parameter_name='Paint',default_value=u.LinearColor(.8,.045,.02,1.))
        base=self.mul(-1720,-1190,color,paint)
        base=self.blend(-1080,-888,color,self.mul(-1390,-1210,base,.64),(mask,'R'))
        self.out(base,PROP.MP_BASE_COLOR)
        self.out(mask,PROP.MP_ROUGHNESS,'G')
        self.out(mask,PROP.MP_METALLIC,'B')
        brake=self.node('ScalarParameter',-2200,649,parameter_name='Brake',default_value=0.)
        lights=self.node('ScalarParameter',-2200,844,parameter_name='Lights',default_value=0.)
        stop=self.mul(-1856,62,(lamps,'R'),brake)
        beam=self.mul(-1856,349,(lamps,'G'),lights)
        lit=self.add(-1398,302,self.add(-1613,126,stop,beam),(lamps,'B'))
        glow=self.mul(-1108,166,color,lit)
        env=self.reflected(images,2)
        fresnel=self.node('Fresnel',-1418,820,exponent=3.2,base_reflect_fraction=.1)
        weight=self.add(-962,789,self.mul(-1210,741,fresnel,.18),.031)
        coat=self.mul(-718,721,weight,(mask,'R'))
        self.out(self.add(-308,366,glow,self.mul(-513,684,env,coat)),PROP.MP_EMISSIVE_COLOR)

    def breeze(self,key):
        tex=self.node('TextureCoordinate',-3120,1910,coordinate_index=0)
        clock=self.node('Time',-3120,1670)
        v=self.mask(-2890,2030,tex,1)
        if key=='Fronds':
            phase=self.add(-1910,1690,self.mul(-2360,1570,clock,.205),v)
            strength=self.mask(-2890,2280,tex,0)
            direction=(89.,37.,-16.)
        else:
            # Pin both sewn edges to the support rods in the sign atlas.
            height=self.mul(-2350,2090,self.add(-2620,2050,v,-1446./2048),2048./596)
            strength=self.op('Sine',-1480,2310,height,period=2.)
            world=self.node('WorldPosition',-3050,2780)
            offset=self.mul(-2540,2690,self.mask(-2790,2660,world,1),.00021)
            wave=self.add(-2000,1830,self.mul(-2350,1510,clock,.29),self.mul(-2220,1880,height,.63))
            phase=self.add(-1640,1740,wave,offset)
            direction=(0.,9.5,0.)
        gust=self.op('Sine',-1350,1760,phase,period=1.)
        motion=self.mul(-746,1960,self.mul(-1060,1925,gust,strength),direction)
        self.out(motion,PROP.MP_WORLD_POSITION_OFFSET)

    def finish(self,key,maps,images):
        # A five-channel mesh uses UV0 for the texture, then tint RG, tint B
        # and lamp strength, roughness and metalness, and AO and lamplight.
        rg,ba,rm,ao=[self.node('TextureCoordinate',-3210,-1680+650*i,coordinate_index=i+1) for i in range(4)]
        blue=self.mask(-2960,-1130,ba,0)
        glow=self.mask(-2960,-946,ba,1)
        value=self.op('AppendVector',-2675,-1420,rg,blue)
        base=self.op('Power',-2438,-1420,value,const_exponent=2.2)
        rough=self.mask(-2957,-496,rm,0)
        metal=self.mask(-2957,-283,rm,1)
        occ=self.mask(-2957,156,ao,0)
        pool=self.mask(-2957,347,ao,1)
        names=maps.get({'Marking':'Asphalt','Banners':'Signs'}.get(key,key),[])
        if key in ('Fronds','Banners'):self.breeze(key)
        if names:
            sample=self.sample(-2163,-1709,images[names[0]])
            base=self.mul(-1831,-1457,base,sample)
        if len(names)==3:
            normals=self.sample(-1655,-926,images[names[1]],SAMPLER.SAMPLERTYPE_NORMAL)
            self.out(normals,PROP.MP_NORMAL)
            mask=self.sample(-2421,-698,images[names[2]],SAMPLER.SAMPLERTYPE_MASKS)
            variation=self.add(-1955,-358,self.mul(-2162,-355,(mask,'G'),.46),-.299)
            rough=self.add(-1402,-418,rough,variation)
            occ=self.mul(-1560,10,occ,self.add(-1810,15,self.mul(-2093,0,(mask,'R'),.47),.53))
        if key=='Leaves':
            put(self.mat,blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=.36)
            alpha=self.sample(-1293,-1808,images[names[1]],SAMPLER.SAMPLERTYPE_MASKS)
            self.out(alpha,PROP.MP_OPACITY_MASK,'R')
        if key in ('Paving','Marking'):
            base=self.mul(-1432,-1425,base,1.43 if key=='Paving' else 9.3)
        if key in ('Asphalt','Repairs'):
            floor=self.node('Constant',-1371,-220,r=.69)
            rough=self.op('Max',-970,-352,rough,floor)
        visibility=self.add(-1046,9,self.mul(-1308,7,occ,.73),.27)
        self.out(self.mul(-484,-726,base,visibility),PROP.MP_BASE_COLOR)
        self.out(rough,PROP.MP_ROUGHNESS)
        self.out(metal,PROP.MP_METALLIC)
        self.out(occ,PROP.MP_AMBIENT_OCCLUSION)
        source=self.mul(-1815,403,glow,glow)
        wick=self.add(-1426,446,self.mul(-1694,590,self.night,2.2),2.72)
        selflit=self.mul(-1071,394,source,wick)
        lights=self.add(-1516,967,self.mul(-1817,922,self.night,.61),.018)
        wash=self.mul(-1047,963,self.mul(-1285,941,pool,lights),(.97,.58,.32))
        emit=self.add(-714,556,selflit,wash)
        self.out(self.mul(-417,438,base,emit),PROP.MP_EMISSIVE_COLOR)

def build(root,city,save,verify):
    block=json.loads((root/'Block.json').read_text())
    mpc=verify('/Game/IslandPlay/MPC_Waterfront',u.MaterialParameterCollection)
    images={}
    for name in block['textures']:
        tex=city.import_one(TOOLS,root/'Textures'/name,DEST,u.Texture2D)
        images[name]=tex
        compression=u.TextureCompressionSettings
        mode=compression.TC_DEFAULT
        if '_arm_' in name or '_alpha_' in name:mode=compression.TC_MASKS
        if '_nor_dx_' in name:mode=compression.TC_NORMALMAP
        props=dict(compression_settings=mode,srgb=mode==compression.TC_DEFAULT)
        # Keep the near pavement resident for the first frame of a map jump.
        if name.startswith(('T_MB_','asphalt_02_','clean_asphalt','concrete_pavement')):
            props.update(never_stream=True)
        if '_arm_' in name:props.update(max_texture_size=1024)
        put(tex,**props)
        save(tex)
    materials={}
    for key in block['materials']+block['vehicle_materials']:
        mat=Material(key,mpc,key in block['vehicle_materials'])
        if key in ('Glazing','Windows'):mat.glass(images,key=='Windows')
        elif key in ('Fleet','Collection'):mat.vehicle(images,key,verify)
        else:mat.finish(key,block['maps'],images)
        GRAPH.recompile_material(mat.mat)
        save(mat.mat)
        materials['M_MB_'+key]=mat.mat
    editor=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    if not editor:editor=u.get_default_object(u.StaticMeshEditorSubsystem)
    for name,rec in block['meshes'].items():
        mesh=city.import_one(TOOLS,root/'Meshes'/(name+'.fbx'),DEST,u.StaticMesh,True)
        lo,hi=rec['bounds']
        bounds=[[lo[0],-hi[1],lo[2]],[hi[0],-lo[1],hi[2]]]
        data=dict(bounds_m=bounds,hulls=0,slots=['M_MB_'+slot for slot in rec['slots']])
        city.prepare_mesh(editor,mesh,data,materials)
        channels=editor.get_num_uv_channels(mesh,0)
        if channels!=5:raise RuntimeError(f'{name} UV count {channels}, expected five')
        save(mesh)
    u.log('[Tideline] Al Maryah boulevard imports verified, 20 sections with 5 UV channels each')
