# Builds the comic-book effect Content/PW/Effects/M_PW_Ink: splits the picture into paint and light, snaps the
# light to a few clean tones, and draws black outlines where depth or surface direction changes sharply.
# Runs before the engine's anti-aliasing.
# Run from the project folder (the game does not need this at run time, only the files it makes):
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/make_ink_material.py -EnablePlugins=PythonScriptPlugin
import unreal

PKG = '/Game/PW/Effects'
mel = unreal.MaterialEditingLibrary

INK = r'''
float2 UV = GetDefaultSceneTextureUV(Parameters, PPI_SceneDepth);
float2 UVc = GetDefaultSceneTextureUV(Parameters, PPI_PostProcessInput0);
float4 BufferSize = GetSceneTextureBufferSize(PPI_SceneDepth);
float2 ColorTexel = GetSceneTextureBufferSize(PPI_PostProcessInput0).zw;
float Res = clamp(GetSceneTextureViewSize(PPI_SceneDepth).y / 1080.0, 0.5, 4.0);
const float3 LumW = float3(0.3, 0.59, 0.11);
float D0 = Depth.r;
float3 N0 = Normal.rgb;
float Model = floor(ShadingModel.r + 0.5);

// How much light falls here = the picture divided by the surface's own paint. Averaged over a few neighbours on
// the same surface, so bumps and glints do not speckle the tones. Dirt and texture are paint, so they never
// count as shadow.
float3 SumC = Color.rgb;
float3 SumB = BaseColor.rgb;
float SumW = 1.0;
float2 Ring[8] = { float2(1, 0), float2(-1, 0), float2(0, 1), float2(0, -1), float2(1.5, 1.5), float2(-1.5, 1.5), float2(1.5, -1.5), float2(-1.5, -1.5) };
for (int r = 0; r < 8; ++r)
{
	float2 O = Ring[r] * Smooth * Res;
	float2 Ud = ClampSceneTextureUV(UV + O * BufferSize.zw, PPI_SceneDepth);
	float W = abs(SceneTextureLookup(Parameters, Ud, PPI_SceneDepth, false).r - D0) < 0.02 * D0 + 2.0 ? 1.0 : 0.0;
	SumC += W * SceneTextureLookup(Parameters, ClampSceneTextureUV(UVc + O * ColorTexel, PPI_PostProcessInput0), PPI_PostProcessInput0, false).rgb;
	SumB += W * SceneTextureLookup(Parameters, Ud, PPI_BaseColor, false).rgb;
	SumW += W;
}
// A little paint is added everywhere, so black leather still has a lit side and a shaded side.
float3 Paint = BaseColor.rgb + 0.015;
float3 LightRGB = SumC / (SumB + 0.015 * SumW);
float Light = max(dot(SumC, LumW) / dot(SumB + 0.015 * SumW, LumW), 1e-6);

// Tones: light snaps to steps BandStops apart, counted from open ground in the sun, with a narrow soft edge.
// Nothing goes further down than ShadeStops, so shade is a colour and never a black hole.
float Stops = log2(Light / max(LightLevel, 1e-6)) + BandOffset;
float T = Stops / max(BandStops, 0.05);
float Q = floor(T) + smoothstep(0.5 - BandSoft, 0.5 + BandSoft, frac(T));
// Brighter than sunlit ground is a reflection or a lamp: left smooth, or wet road breaks up into patches.
Q = lerp(Q, T, smoothstep(0.0, 0.1, T));
float Toned = max(lerp(T, Q, Bands) * BandStops, -ShadeStops) - BandOffset;
float3 Tint = clamp(LightRGB / max(dot(LightRGB, LumW), 1e-6), 0.6, 1.5);
float3 C = Paint * Tint * exp2(Toned) * LightLevel;

// Sky, signs, lit windows and other things that make their own light stay as they are.
float Glow = max(Model < 0.5 ? 1.0 : 0.0, smoothstep(3.0, 4.0, Stops));
C = lerp(C, Color.rgb, Glow);

// Skin and eyes keep the picture as it was lit. Their paint is not in the base-colour buffer the way other
// surfaces' is (skin is drawn through the subsurface pass), so repainting them leaves a flat mask with no face.
if (Model == 3.0 || Model == 5.0 || Model == 9.0) { C = lerp(C, Color.rgb, SkinKeep); }

// Outlines: heavier on what is near, lighter in the distance, and faint on leaves (or trees turn into black scribble).
float Weight = lerp(NearWeight, FarWeight, saturate(D0 / max(WeightDistance, 1.0)));
float2 Off = BufferSize.zw * LineWidth * Weight * Res;
float2 Dir[4] = { float2(1, 0), float2(-1, 0), float2(0, 1), float2(0, -1) };
float D[4];
float NSum = 0;
float DMin = D0;
for (int i = 0; i < 4; ++i)
{
	float2 U = ClampSceneTextureUV(UV + Dir[i] * Off, PPI_SceneDepth);
	D[i] = SceneTextureLookup(Parameters, U, PPI_SceneDepth, false).r;
	DMin = min(DMin, D[i]);
	NSum += 1.0 - dot(SceneTextureLookup(Parameters, U, PPI_WorldNormal, false).rgb, N0);
}
// Second difference of depth: zero along a flat surface however steeply it runs away, large at a silhouette.
float Lap = abs(D[0] + D[1] - 2.0 * D0) + abs(D[2] + D[3] - 2.0 * D0);
float DE = smoothstep(DepthEdge, DepthEdge * 2.0, Lap / max(DMin, 1.0));
// Creases: only near the camera, or distant buildings turn into a black scribble (and the sky has no surface).
float NE = smoothstep(NormalEdge, NormalEdge * 2.0, NSum) * saturate(1.0 - D0 / FadeDistance);
// Skin, hair and eyes keep their outline but hardly any creases, or faces look scribbled on.
if (Model == 3.0 || Model == 5.0 || Model == 7.0 || Model == 9.0) { NE *= 0.2; }
// Plants a place has marked (stencil 7) count as leaves too, where they are what is in front.
bool Marked = floor(Stencil.r + 0.5) == 7.0 && CustomDepth.r <= D0 + 2.0;
float Leaf = (Model == 6.0 || Model == 2.0 || Marked) ? LeafInk : 1.0;
return lerp(C, float3(0, 0, 0), saturate(max(DE, NE)) * Ink * Leaf);
'''

def build(name, location, code, extra, params):
    path = PKG + '/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, PKG, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('material_domain', unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property('blendable_location', location)
    inputs = []
    y = -600
    for label, cls, tex in extra:
        e = mel.create_material_expression(mat, cls, -900, y)
        if tex is not None:
            e.set_editor_property('scene_texture_id', tex)
        inputs.append((label, e))
        y += 200
    for label, value in params:
        e = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, y)
        e.set_editor_property('parameter_name', label)
        e.set_editor_property('default_value', value)
        inputs.append((label, e))
        y += 100
    custom = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property('code', code.strip())
    custom.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property('description', name)
    pins = []
    for label, _ in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', label)
        pins.append(pin)
    custom.set_editor_property('inputs', pins)
    for label, e in inputs:
        if not mel.connect_material_expressions(e, '', custom, label):
            unreal.log_error('PWINK %s: could not connect %s' % (name, label))
    mel.connect_material_property(custom, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    unreal.log_warning('PWINK %s saved: %s' % (name, unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)))

ST = unreal.MaterialExpressionSceneTexture
build('M_PW_Ink', unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF, INK,
    [('Color', ST, unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0), ('Depth', ST, unreal.SceneTextureId.PPI_SCENE_DEPTH),
     ('Normal', ST, unreal.SceneTextureId.PPI_WORLD_NORMAL), ('BaseColor', ST, unreal.SceneTextureId.PPI_BASE_COLOR),
     ('ShadingModel', ST, unreal.SceneTextureId.PPI_SHADING_MODEL_ID), ('Stencil', ST, unreal.SceneTextureId.PPI_CUSTOM_STENCIL),
     ('CustomDepth', ST, unreal.SceneTextureId.PPI_CUSTOM_DEPTH)],
    [('LineWidth', 2.0), ('NearWeight', 1.5), ('FarWeight', 0.6), ('WeightDistance', 4000.0), ('DepthEdge', 0.02), ('NormalEdge', 0.5),
     ('FadeDistance', 6000.0), ('Ink', 1.0), ('LeafInk', 0.2), ('LightLevel', 1.0), ('Smooth', 2.0), ('Bands', 0.9), ('BandStops', 1.3),
     ('BandSoft', 0.1), ('BandOffset', 0.0), ('ShadeStops', 2.6), ('SkinKeep', 1.0)])
