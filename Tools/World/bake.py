"""Bake forge.py and tracery.py outputs with UnrealEditor -run=pythonscript."""
from pathlib import Path
import os
import unreal as u

src = Path(os.environ.get("MVZ_FORGE", "/private/tmp/mvz-sanctuary"))
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
lib = u.MaterialEditingLibrary
base = "/Game/MVZ/World"


def put(item, **kw):
    for k,v in kw.items():
        item.set_editor_property(k,v)
    return item


def load(path):
    mesh = path.suffix=='.obj'
    folder = base + ("/Meshes" if mesh else "/Textures")
    task = put(u.AssetImportTask(),automated=True, replace_existing=True, replace_existing_settings=True,
               destination_path=folder, filename=str(path), save=True)
    tools.import_asset_tasks([task])
    for m in task.get_objects():
        if isinstance(m,u.StaticMesh):
            b=m.get_bounding_box()
            u.log("Sanctuary mesh "+str(m)+" bounds "+str(b.min)+" / "+str(b.max))
            return m
        if isinstance(m,u.Texture2D):
            if path.stem.endswith("N"):
                put(m, srgb=False, compression_settings=u.TextureCompressionSettings.TC_NORMALMAP)
            elif path.stem=="T_Nimbus":
                put(m,srgb=False,compression_settings=u.TextureCompressionSettings.TC_MASKS)
            else:
                put(m,srgb=True, compression_settings=u.TextureCompressionSettings.TC_DEFAULT)
            assert assets.save_loaded_asset(m,False)
            return m
    raise RuntimeError("Import failed for "+str(path))


def expr(name,x,y,**kwargs):
    cls=getattr(u,'MaterialExpression'+name)
    return put(lib.create_material_expression(mat,cls,x,y),**kwargs)


def connect(source,target,port='',pin=''):
    assert lib.connect_material_expressions(source,pin,target,port), port


def output(source,field,pin=''):
    assert lib.connect_material_property(source,pin,getattr(u.MaterialProperty,'MP_'+field)),field


def material(name, unlit=False, additive=False, two=False):
    global mat
    folder = base+'/Materials'
    path = folder+'/M_'+name
    mat = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset('M_'+name,folder,u.Material,u.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    if unlit:
        put(mat,shading_model=u.MaterialShadingModel.MSM_UNLIT)
    if additive:
        put(mat,blend_mode=u.BlendMode.BLEND_ADDITIVE)
    put(mat,two_sided=two,used_with_instanced_static_meshes=True)
    if name in ("Masonry","Granite","Basalt","Chalk","Iron","Bark"):
        put(mat,used_with_nanite=True)


def save():
    selected = os.environ.get("MVZ_UPDATE_MATERIAL", "")
    if selected and mat.get_name() not in selected.split(","):
        return
    lib.recompile_material(mat)
    assert assets.save_loaded_asset(mat,False)
    u.log("Sanctuary material "+str(mat))


def code(name,shader,y=0,**sources):
    inputs = [put(u.CustomInput(),input_name=k) for k in sources]
    node = expr('Custom',-375,y,description=name,code=shader,inputs=inputs)
    for k,v in sources.items():
        connect(v,node,k)
    return node


def tex(name):
    return assets.load_asset(base+'/Textures/T_'+name)


def color(rgb, x=-900, y=0):
    return expr('Constant3Vector',x,y,constant=u.LinearColor(*rgb,1))


def solid(name, texture, tint, metal=0, factor=1, luminous=0, two=False):
    material(name,two=two)
    rgb=expr('TextureSample',-1100,-400,texture=tex(texture))
    n=expr('TextureSample',-1100,450,texture=tex(texture+'N'),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    if factor!=1:
        uv=expr('TextureCoordinate',-1450,0,u_tiling=factor,v_tiling=factor)
        connect(uv,rgb,'UVs')
        connect(uv,n,'UVs')
    mix=expr('Multiply',-590,-300)
    connect(rgb,mix,'A')
    connect(color(tint,-1100,-670),mix,'B')
    output(mix,'BASE_COLOR')
    output(n,'NORMAL')
    if name in ("Bark","Sedge","Autumn"):
        output(expr("Constant",-390,0,r=.85),"ROUGHNESS")
    else:
        output(rgb,'ROUGHNESS','A')
    if metal:
        output(expr("Constant",-390,0,r=metal),"METALLIC")
    if luminous:
        gain=expr('Multiply',-280,200,const_b=luminous)
        connect(mix,gain,'A')
        output(gain,'EMISSIVE_COLOR')
    save()


if os.environ.get("MVZ_FOLIAGE_ONLY") == "1":
    for name in ("Yew","Sedge","Leaves"):
        load(src / ("SM_" + name + ".obj"))
elif os.environ.get("MVZ_MATERIALS_ONLY") != "1":
    meshes = (
        "Astrolabe Bier Block Brazier Censer Cloister Fire Gable Lancet Leaves Moulding "
        "Pale Pavement Pier Pinnacle Rose Scree Sedge Slab Spandrel Stela Yew"
    )
    for name in meshes.split():
        load(src / ("SM_" + name + ".obj"))
    for name in "Ashlar AshlarN Grit GritN Nimbus Paving PavingN".split():
        load(src / ("T_" + name + ".png"))

# Preserve the filigree. Automatic geometric reduction can remove entire
# concentric lines from this perfectly flat inlay on non-Nanite renderers.
for mesh in ("Astrolabe","Yew","Sedge","Leaves"):
    detail = assets.load_asset(base+"/Meshes/SM_"+mesh)
    settings = detail.get_editor_property("nanite_settings")
    if settings.get_editor_property("enabled"):
        put(settings,enabled=False)
        put(detail,nanite_settings=settings)
        assert assets.save_loaded_asset(detail,False)
        u.log("Sanctuary preserved full geometry for "+mesh)

solid("Pavement","Paving",(.31,.30,.286),.13,two=True)
solid("Masonry","Ashlar",(.28,.276,.269),factor=.54,two=True)
solid("Chalk","Grit",(.48,.428,.344))
solid("Basalt","Grit",(.145,.147,.162))
solid("Granite","Grit",(.35,.344,.335))
solid("Bronze","Grit",(.68,.39,.148),.69,luminous=.54,two=True)
solid("Bark","Grit",(.105,.078,.067),factor=1.5)
solid("Iron","Grit",(.11,.087,.07),.72)
solid("Sedge","Grit",(.49,.29,.098),luminous=.055,two=True)
solid("Autumn","Grit",(.78,.28,.044),luminous=.1,two=True)
solid("Wax","Grit",(.95,.62,.27),luminous=.51)

for name,value in [('Coal',(5.8,.52,.039)),('Cyan',(.13,1.48,1.82))]:
    material(name,unlit=True)
    output(color(value),"EMISSIVE_COLOR")
    save()

# Move the tiny instanced sparks on the GPU. They fade at both ends of a
# lifetime so the wrap from the rising plume back to the hearth is invisible.
material("Amber",unlit=True,additive=True,two=True)
embers = "float age=frac(phase*17.+clockT*(.62+phase*.49));\n"
motion = embers + """
float gust = 4.*clockT + phase*173.;
return float3(26.*age+12.*sin(gust),9.*cos(gust),110.*age-34.);
"""
glow = embers + """
float f = smoothstep(0.,.11,age) * (1.-smoothstep(.59,1.,age));
return float3(5.2,1.55,.18)*f;
"""
sources = dict(clockT=expr("Time",-875,0),phase=expr("PerInstanceRandom",-875,265))
motion_node = code("Convection",motion,y=370,**sources)
output(motion_node,"WORLD_POSITION_OFFSET")
output(code("Cooling",glow,**sources),"EMISSIVE_COLOR")
output(expr("Constant",-345,-260,r=1.0),"OPACITY")
save()

sky = """
float3 d = normalize(-eye);
float2 uv = float2(atan2(d.y,d.x)*0.63661977,asin(clamp(d.z,-1.0,1.0))*0.63661977);
float3 v = Texture2DSample(Atlas,AtlasSampler,uv*float2(1.0,1.6)+float2(clockT*.00036,.167)).rgb;
float3 s = Texture2DSample(Atlas,AtlasSampler,uv*float2(2.0,3.8)-float2(clockT*.00015,.345)).rgb;
float haze = pow(saturate(1.0-d.z),4.0);
float covering = smoothstep(.325,.78,v.r*.62+s.g*.38);
float3 moon = normalize(float3(1,-.188,.286));
float r = length(d-moon);
float disc = 1.0-smoothstep(.032,.0335,r);
float detail = Texture2DSample(Atlas,AtlasSampler,d.yz*5.7).g;
float halo = exp(-11*r);
float3 rgb = lerp(float3(.004,.009,.035),float3(.118,.235,.33),haze);
rgb += float3(.39,.64,1.0)*halo;
rgb += float3(.64,.90,1.)*pow(halo,3.0)*.65;
float stars = Texture2DSample(Atlas,AtlasSampler,uv).b;
rgb += stars*.73*(1.-haze);
rgb = lerp(rgb,rgb*float3(.16,.18,.27)+float3(.012,.017,.024)*s.g,covering*.89);
rgb += (float3(1.05,2.1,3.8)+float3(3.2,3.4,3.8)*smoothstep(.31,.77,detail))*disc;
rgb += float3(.28,.50,.89)*exp(-17.*r);
// The distant valley is cut into two overlapping ridgelines beyond the trees.
float escarpment = Texture2DSample(Atlas,AtlasSampler,float2(uv.x*1.50,.27)).r;
float forest = Texture2DSample(Atlas,AtlasSampler,float2(uv.x*4.5,.51)).g;
float ridge1 = .052 + .108*escarpment + .016*forest;
float ridge2 = .006 + .081*forest + .022*escarpment;
rgb = lerp(rgb,float3(.074,.131,.20),.74*(1.-smoothstep(ridge1-.004,ridge1,d.z)));
rgb = lerp(rgb,float3(.066,.099,.149),.8*(1.-smoothstep(ridge2-.002,ridge2,d.z)));
return rgb;
"""

fire = """
float2 uv = coord;
float t = clockT*1.32+phase*6.;
float noiseA=Texture2DSample(Atlas,AtlasSampler,uv*float2(.45,.32)+float2(t*.03,-t*.47)).g;
float noiseB=Texture2DSample(Atlas,AtlasSampler,uv*float2(.23,.44)-float2(t*.03,t*.23)).r;
float f=uv.x*2.-1.+uv.y*((noiseB-.5)*.81+sin(t*3.1+uv.y*8.)*.26);
float g=saturate(1.-abs(f)*(1.23+uv.y*2.0)-uv.y*1.0+(noiseA-.54)*.98+(noiseB-.51)*.64);
g *= smoothstep(0.,.09,uv.y)*(1.-smoothstep(.77,1.,uv.y));
return g*float3(2.7,.39,.025)+g*g*g*float3(6.,3.7,.81);
"""

for name,source in (("Midnight",sky),("Embers",fire)):
    material(name,unlit=True,additive=name=="Embers",two=True)
    common=dict(clockT=expr("Time",-875,0),Atlas=expr("TextureObject",-875,265,texture=tex("Nimbus"),
                sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS))
    if name=="Midnight":
        put(mat,is_sky=True)
        args=dict(eye=expr("CameraVectorWS",-875,-300))
    else:
        args=dict(coord=expr("TextureCoordinate",-875,-300),phase=expr("PerInstanceRandom",-875,-545))
        output(expr("Constant",-345,285,r=.93),"OPACITY")
    output(code(name,source,**common,**args),"EMISSIVE_COLOR")
    save()

u.log("Sanctuary bake complete")
