"""Rebuild the unlit, animated night and its ocean reflection. No external textures."""
from pathlib import Path
import unreal as u

folder, name = "/Game/MVZ/Magic", "M_StarHorizon"
lib = u.MaterialEditingLibrary
assets = u.EditorAssetLibrary
asset = folder + "/" + name
mat = assets.load_asset(asset) if assets.does_asset_exist(asset) else u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())


def put(item,**fields):
    for key,value in fields.items():
        item.set_editor_property(key,value)
    return item

def expr(kind,x,y,**kwargs):
    cls = getattr(u,"MaterialExpression"+kind)
    return put(lib.create_material_expression(mat,cls,x,y),**kwargs)

shader = (Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/"Tools"/"StarHorizon.hlsl").read_text()
existing = lib.get_material_property_input_node(mat, u.MaterialProperty.MP_EMISSIVE_COLOR)
if existing and isinstance(existing, u.MaterialExpressionCustom):
    put(existing,code=shader)
else:
    put(mat,shading_model=u.MaterialShadingModel.MSM_UNLIT,two_sided=True,is_sky=True)
    sources = {
        "eye":expr("CameraVectorWS",-990,-500),
        "heading":expr("VectorParameter",-990,-240,parameter_name="Heading",default_value=u.LinearColor(1,0,0,0)),
        "inst":expr("ScalarParameter",-990,30,parameter_name="Phase",default_value=2.5),
        "atlas":expr("TextureObject",-990,300,texture=assets.load_asset("/Game/MVZ/World/Textures/T_Nimbus"),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    }
    node = expr("Custom",-400,-190,description="Event horizon and reflecting sea",code=shader,
                inputs=[put(u.CustomInput(),input_name=k) for k in sources])
    for key,source in sources.items():
        assert lib.connect_material_expressions(source,"",node,key)
    assert lib.connect_material_property(node,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
lib.recompile_material(mat)
assert assets.save_loaded_asset(mat,False)
u.log("MVZ StarHorizon saved")
