"""Create the runtime vertex-colour light material used by the spell geometry."""
import unreal as u

folder = "/Game/MVZ/Magic"
name = "M_RuneLight"
tools = u.AssetToolsHelpers.get_asset_tools()
lib = u.MaterialEditingLibrary
mat = u.EditorAssetLibrary
asset = folder + "/" + name
m = mat.load_asset(asset) if mat.does_asset_exist(asset) else tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
lib.delete_all_material_expressions(m)
m.set_editor_property("blend_mode", u.BlendMode.BLEND_ADDITIVE)
m.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("two_sided", True)
vc = lib.create_material_expression(m,u.MaterialExpressionVertexColor,-650,-250)
gain = lib.create_material_expression(m,u.MaterialExpressionScalarParameter,-650,75)
gain.set_editor_property("parameter_name","Gain")
gain.set_editor_property("default_value",6.0)
product = lib.create_material_expression(m,u.MaterialExpressionMultiply,-325,-165)
assert lib.connect_material_expressions(vc,"",product,"A")
assert lib.connect_material_expressions(gain,"",product,"B")
assert lib.connect_material_property(product,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
assert lib.connect_material_property(vc,"A",u.MaterialProperty.MP_OPACITY)
lib.recompile_material(m)
assert mat.save_loaded_asset(m,False)
u.log("MVZ spell material prepared")
