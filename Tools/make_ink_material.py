# Builds the comic-book effects in Content/PW/Effects:
#   M_PW_Ink   - flattens colour into bands, fills deep shadow with black and draws black outlines where
#                depth or surface direction changes sharply. Runs before the engine's anti-aliasing.
#   M_PW_Print - cross-hatching in the shadows, paper grain and slightly rough edges. Runs on the finished picture.
# Run from the project folder (the game does not need this at run time, only the files it makes):
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/make_ink_material.py -EnablePlugins=PythonScriptPlugin
import unreal

PKG = '/Game/PW/Effects'
mel = unreal.MaterialEditingLibrary

NOISE = r'''
struct FPWNoise
{
	float H(float2 P) { return frac(sin(dot(P, float2(12.9898, 78.233))) * 43758.5453); }
	float N(float2 P)
	{
		float2 I = floor(P);
		float2 F = frac(P);
		F = F * F * (3.0 - 2.0 * F);
		return lerp(lerp(H(I), H(I + float2(1, 0)), F.x), lerp(H(I + float2(0, 1)), H(I + float2(1, 1)), F.x), F.y);
	}
};
FPWNoise PWNoise;
'''

INK = r'''
float2 UV = GetDefaultSceneTextureUV(Parameters, PPI_SceneDepth);
float4 BufferSize = GetSceneTextureBufferSize(PPI_SceneDepth);
float4 ViewSize = GetSceneTextureViewSize(PPI_SceneDepth);
float Res = max(1.0, ViewSize.y / 1080.0);
float D0 = Depth.r;
float3 N0 = Normal.rgb;

// Flat colour: of the four corners round this pixel, take the average of the calmest one.
// That wipes out texture detail inside a shape but keeps the shape's edge sharp.
float2 UVc = GetDefaultSceneTextureUV(Parameters, PPI_PostProcessInput0);
float2 Step = GetSceneTextureBufferSize(PPI_PostProcessInput0).zw * FlatRadius * Res * 0.5;
float3 G[25];
for (int gy = 0; gy < 5; ++gy)
{
	for (int gx = 0; gx < 5; ++gx)
	{
		float2 U = ClampSceneTextureUV(UVc + float2(gx - 2, gy - 2) * Step, PPI_PostProcessInput0);
		G[gy * 5 + gx] = SceneTextureLookup(Parameters, U, PPI_PostProcessInput0, false).rgb;
	}
}
float3 Best = Color.rgb;
float BestVar = 1e20;
for (int q = 0; q < 4; ++q)
{
	int ox = (q % 2) * 2;
	int oy = (q / 2) * 2;
	float3 M = 0;
	float3 M2 = 0;
	for (int qy = 0; qy < 3; ++qy)
	{
		for (int qx = 0; qx < 3; ++qx)
		{
			float3 S = G[(oy + qy) * 5 + ox + qx];
			M += S;
			M2 += S * S;
		}
	}
	M /= 9.0;
	float Var = dot(abs(M2 / 9.0 - M * M), float3(1, 1, 1)) / max(dot(M, M), 1e-8);
	if (Var < BestVar) { BestVar = Var; Best = M; }
}
float3 C = lerp(Color.rgb, Best, Flat);

// Bands: brightness snaps to steps (BandStops photographic stops apart) instead of shading smoothly.
float Lum = max(dot(C, float3(0.3, 0.59, 0.11)) * Exposure, 1e-5);
float T = log2(Lum) / max(BandStops, 0.05);
float Q = floor(T) + smoothstep(0.35, 0.65, frac(T));
C *= lerp(1.0, exp2((Q - T) * BandStops), Bands);
Lum = max(dot(C, float3(0.3, 0.59, 0.11)) * Exposure, 1e-5);

// Deep shadow is filled with black.
float Lit = smoothstep(ShadowLevel, ShadowLevel + max(ShadowSoft, 0.0001), Lum);
C *= lerp(1.0 - ShadowInk, 1.0, Lit);

// Outlines: heavier on what is near, lighter in the distance.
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
return lerp(C, float3(0, 0, 0), saturate(max(DE, NE)) * Ink);
'''

PRINT = NOISE + r'''
float2 UV = GetDefaultSceneTextureUV(Parameters, PPI_PostProcessInput0);
float4 BufferSize = GetSceneTextureBufferSize(PPI_PostProcessInput0);
float4 ViewSize = GetSceneTextureViewSize(PPI_PostProcessInput0);
float Res = max(1.0, ViewSize.y / 1080.0);
// Pixels as they would be on a 1080p screen, so the print looks the same size on any screen.
float2 Px = UV * BufferSize.xy / Res;

// Rough edges: the picture is read through a slightly uneven sheet, so no line is perfectly clean.
float2 Wobble = float2(PWNoise.N(Px / 5.0), PWNoise.N(Px / 5.0 + 37.0)) - 0.5;
float2 U = ClampSceneTextureUV(UV + Wobble * Rough * 2.0 * Res * BufferSize.zw, PPI_PostProcessInput0);
float3 C = SceneTextureLookup(Parameters, U, PPI_PostProcessInput0, false).rgb;
float L = dot(C, float3(0.3, 0.59, 0.11));

// Hatching: lines in the shadows that get wider as it gets darker, crossed by a second set in the darkest half.
float Dark = 1.0 - smoothstep(BlackLevel, max(HatchLevel, BlackLevel + 0.001), L);
float A = abs(frac((Px.x + Px.y) / HatchSpacing) - 0.5) * 2.0;
float B = abs(frac((Px.x - Px.y) / HatchSpacing) - 0.5) * 2.0;
float W1 = Dark * 0.75;
float W2 = saturate(Dark * 2.0 - 1.0) * 0.75;
float AA = 1.0 / max(HatchSpacing, 1.0);
float H1 = (1.0 - smoothstep(W1 - AA, W1 + AA, A)) * step(0.02, W1);
float H2 = (1.0 - smoothstep(W2 - AA, W2 + AA, B)) * step(0.02, W2);
C *= 1.0 - HatchInk * max(H1, H2);

// Paper: fine grain plus slow mottling.
float Paper = (PWNoise.H(floor(Px / 1.5)) - 0.5) * 2.0 + (PWNoise.N(Px / 40.0) - 0.5);
C *= 1.0 - Grain * Paper;
return C;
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
     ('Normal', ST, unreal.SceneTextureId.PPI_WORLD_NORMAL), ('Exposure', unreal.MaterialExpressionEyeAdaptation, None)],
    [('LineWidth', 2.0), ('NearWeight', 1.5), ('FarWeight', 0.6), ('WeightDistance', 4000.0), ('DepthEdge', 0.02), ('NormalEdge', 0.5),
     ('FadeDistance', 6000.0), ('Ink', 1.0), ('ShadowLevel', 0.04), ('ShadowSoft', 0.02), ('ShadowInk', 0.8),
     ('Flat', 1.0), ('FlatRadius', 3.0), ('Bands', 0.8), ('BandStops', 1.0)])
build('M_PW_Print', unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING, PRINT,
    [('Color', ST, unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)],
    [('BlackLevel', 0.03), ('HatchLevel', 0.22), ('HatchInk', 0.7), ('HatchSpacing', 6.0), ('Grain', 0.04), ('Rough', 0.6)])
