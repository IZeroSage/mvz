"""Author the skeletal burn mask and small opaque ash chips used by Star Horizon."""
import unreal as u
from pathlib import Path
lib = u.MaterialEditingLibrary
assets = u.EditorAssetLibrary
folder = '/Game/MVZ/Magic'
tools = u.AssetToolsHelpers.get_asset_tools()
def put(item, **kw):
    for k,v in kw.items():
        item.set_editor_property(k,v)
    return item

def node(kind,x,y,**kw):
    return put(lib.create_material_expression(m,getattr(u,"MaterialExpression"+kind),x,y),**kw)

def save():
    lib.recompile_material(m)
    assert assets.save_loaded_asset(m,False)
    u.log('MVZ void saved '+m.get_name())

def link(a,b,port):
    assert lib.connect_material_expressions(a,'',b,port), port

def output(a,key):
    assert lib.connect_material_property(a,'',getattr(u.MaterialProperty,'MP_'+key)),key

name='M_VoidConsume'
shader = (Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Tools'/'VoidConsume.hlsl').read_text()
if not assets.does_asset_exist(folder+'/'+name):
    m=tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    put(m,blend_mode=u.BlendMode.BLEND_MASKED,shading_model=u.MaterialShadingModel.MSM_UNLIT,two_sided=True,used_with_skeletal_mesh=True)
    loc=node('Subtract',-1100,-390)
    link(node('WorldPosition',-1540,-570),loc,"A")
    link(node('ActorPositionWS',-1540,-320),loc,"B")
    sources={'pos':loc,
             't':node('ScalarParameter',-1100,-120,parameter_name='Burn',default_value=.35),
             'clockV':node('ScalarParameter',-1100,100,parameter_name='ErosionTime',default_value=1.),
             'atlas':node('TextureObject',-1100,370,texture=assets.load_asset('/Game/MVZ/World/Textures/T_Nimbus'),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS),
             'albedo':node('TextureSample',-1100,720,texture=assets.load_asset('/Game/MVZ/Characters/Zombie/whiteclown_diffuse')),
             'normalV':node('PixelNormalWS',-1100,1100)}
    graph = node('Custom',-655,-170,description="Vanishing into ash",code=shader,inputs=[put(u.CustomInput(),input_name=k) for k in sources],output_type=u.CustomMaterialOutputType.CMOT_FLOAT4)
    for k,v in sources.items():
        link(v,graph,k)
    for ch,out,y in [(True,'EMISSIVE_COLOR',-270),(False,'OPACITY_MASK',70)]:
        mask=node('ComponentMask',-290,y,r=ch,g=ch,b=ch,a=not ch)
        link(graph,mask,'')
        output(mask,out)
else:
    m=assets.load_asset(folder+'/'+name)
    mask=lib.get_material_property_input_node(m,u.MaterialProperty.MP_EMISSIVE_COLOR)
    put(lib.get_inputs_for_material_expression(m,mask)[0],code=shader)
save()
name='M_VoidAsh'
if not assets.does_asset_exist(folder+'/'+name):
    m=tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    put(m,shading_model=u.MaterialShadingModel.MSM_UNLIT,two_sided=True)
    output(node('VertexColor',-285,0),'EMISSIVE_COLOR')
    save()
