"""Build the short close-up version of Dreyar's material, leaving the FBX import intact.

Use the UE Python commandlet. Animate the Mouth scalar in [0,1] and restore
dreyar_M3 after the shot. Positions below are the bind pose in SK_Hero's units.
"""
import unreal as u

# The lip boundary occurs twice in the UV atlas. The centre of the upper rim
# is vertex 5533 (217.83,873.33) / (22.27,786.61), the lower one is vertex
# 4915 (217.69,874.32) / (25.10,786.70). Use bind-space weights at the seam.
motion = """
float2 px = coord * 1024.;
bool face = px.x>148. && px.x<289. && px.y>855. && px.y<927.;
bool inner = px.x>1. && px.x<58. && px.y>692. && px.y<870.;
if (!(face || inner)) return float3(0.,0.,0.);

float lateral = abs(restPos.x-.1);
float front = restPos.y;
float height = restPos.z;
float seam = 92.5-.09*lateral-.021*lateral*lateral;
float lower = max(1.-smoothstep(seam-1.,seam+1.,front),
                  1.-smoothstep(1516.95,1518.2,height));
float side = min(abs(px.y-786.4),55.);
if (inner) lower *= smoothstep(18.85,19.5,px.x-.00595*side*side);
float lip = lower*(1.-smoothstep(5.,25.,lateral))*(1.-smoothstep(1519.9,1524.6,height));
float chin = .62*(1.-smoothstep(1510.,1517.3,height))*(1.-smoothstep(23.,42.,lateral));
float w = max(lip,chin)*smoothstep(52.,77.,front)*smoothstep(1467.,1488.,height);

// The FBX has no teeth or tongue. Keep the two deep, hidden rims overlapped
// when the lower lip moves so the sky cannot show through the open pocket.
if (inner) {
    float depth = smoothstep(38.,40.4,px.x-.0015*side*side) * (1.-smoothstep(14.,18.5,lateral));
    w = lerp(w,-.77*(1.-smoothstep(10.,23.,lateral)),depth);
}
return float3(0.,0.,-.54*saturate(opening)*w);
"""

# Preserve the original albedo, specular and normal map throughout the mesh.
# Only darken the actual oral cavity and soften the adjacent inner lip edge.
shadow = """
float2 px = coord * 1024.;
float inside = (px.x>1. && px.x<58. && px.y>692. && px.y<870.) ? 1. : 0.;
float across = abs(px.x-217.9);
float lineY = 873.66 - .64 * smoothstep(0.,10.,across);
float rim = (1.-smoothstep(.42,1.56,abs(px.y-lineY))) * (1.-smoothstep(8.,22.,across));
float sh = smoothstep(0.,.46,saturate(opening)) * max(inside*.955,rim*.68);
return float3(1.-sh,1.-sh,1.-sh);
"""

assets = u.EditorAssetLibrary
lib = u.MaterialEditingLibrary
folder, name = "/Game/MVZ/Magic", "M_Word"
path = folder + "/" + name
mat = assets.load_asset(path) if assets.does_asset_exist(path) else u.AssetToolsHelpers.get_asset_tools().create_asset(
    name, folder, u.Material, u.MaterialFactoryNew())
hero = "/Game/MVZ/Characters/Hero/"
albedo, normal = [assets.load_asset(hero + item) for item in ("Dreyar_diffuse", "Dreyar_normal")]
assert mat and albedo and normal


def props(obj, **fields):
    for key, value in fields.items():
        obj.set_editor_property(key, value)
    return obj


def expr(kind, x, y, **fields):
    cls = getattr(u, "MaterialExpression" + kind)
    return props(lib.create_material_expression(mat, cls, x, y), **fields)


def wire(source, target, key):
    assert lib.connect_material_expressions(source, "", target, key), key


def shader(label, y, source, **inputs):
    pins = [props(u.CustomInput(), input_name=key) for key in inputs]
    node = expr("Custom", -950, y, description=label, code=source, inputs=pins)
    for key, item in inputs.items():
        wire(item, node, key)
    return node


lib.delete_all_material_expressions(mat)
props(mat, used_with_skeletal_mesh=True, shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT)
base = expr("TextureSample", -890, -540, texture=albedo)
bump = expr("TextureSample", -400, 150, texture=normal, sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
params = dict(coord=expr("TextureCoordinate", -1450, -180),
              opening=expr("ScalarParameter", -1450, 60, parameter_name="Mouth", default_value=0.))
offset = shader("Lower lip and chin (cm)", 375, motion,
                restPos=expr("PreSkinnedPosition", -1450, 480), **params)
shade = shader("Lip pocket occlusion", -150, shadow, **params)
diffuse = expr("Multiply", -470, -360)
wire(base, diffuse, "A")
wire(shade, diffuse, "B")
mask = expr("ComponentMask", -690, -42, r=True, g=False, b=False, a=False)
wire(shade, mask, "")
spec = expr("Multiply", -440, -60, const_b=.5)
wire(mask, spec, "A")
for node, prop in ((diffuse, "BASE_COLOR"), (bump, "NORMAL"), (spec, "SPECULAR"), (offset, "WORLD_POSITION_OFFSET")):
    slot = getattr(u.MaterialProperty, "MP_" + prop)
    assert lib.connect_material_property(node, "", slot), prop
    assert lib.get_material_property_input_node(mat, slot) == node
lib.recompile_material(mat)
assert assets.save_loaded_asset(mat, False)
u.log("MVZ voice material saved: " + mat.get_path_name())
