# Brings the shapes in Art/Energy into the game (Content/PW/Energy/SM_<name>) and makes the two glowing materials they
# wear. All of it is our own work, so it is kept in git. Run from the project folder after changing a shape or this file:
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/import_energy.py -EnablePlugins=PythonScriptPlugin
import os
import unreal as u

SRC = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()), 'Art', 'Energy')
DST = '/Game/PW/Energy'
mel = u.MaterialEditingLibrary
eal = u.EditorAssetLibrary

# ---- the glow ----
NOISE = '''
struct FN
{
	static float Hash(float2 P) { return frac(sin(dot(P, float2(127.1, 311.7))) * 43758.5453); }
	// Soft noise that joins up with itself after Round steps in the second direction, so there is no seam round a tube.
	static float Soft(float2 P, float Round)
	{
		float2 I = floor(P);
		float2 F = P - I;
		F = F * F * (3.0 - 2.0 * F);
		float Y0 = I.y - Round * floor(I.y / Round);
		float Y1 = (I.y + 1.0) - Round * floor((I.y + 1.0) / Round);
		return lerp(lerp(Hash(float2(I.x, Y0)), Hash(float2(I.x + 1.0, Y0)), F.x), lerp(Hash(float2(I.x, Y1)), Hash(float2(I.x + 1.0, Y1)), F.x), F.y);
	}
};
'''
ENERGY = NOISE + '''
float Round = max(1.0, round(AcrossCount));
float2 P = float2(UV.x * AlongCount - Clock * Flow, UV.y * Round);
float N = FN::Soft(P, Round) * 0.55 + FN::Soft(P * float2(2.0, 2.0) + 7.3, Round * 2.0) * 0.3 + FN::Soft(P * float2(4.0, 4.0) + 3.1, Round * 4.0) * 0.15;
// Bright threads where the noise crosses its middle, as in a plasma ball.
float Threads = pow(saturate(1.0 - abs(N - 0.5) * 7.0), 2.0);
float Facing = saturate(abs(dot(normalize(Normal), normalize(Eye))));
// Rim 0: a soft body, brightest in the middle. Rim 1: a hollow shell, brightest at its edge.
float Shape = lerp(pow(Facing, 1.6), pow(1.0 - Facing, 1.8) + 0.08, Rim);
float Ends = lerp(1.0, smoothstep(0.0, StartSoft + 0.001, UV.x) * (1.0 - smoothstep(1.0 - EndSoft - 0.001, 1.0, UV.x)), SoftEnds);
float Whole = smoothstep(Dissolve - 0.12, Dissolve + 0.12, N * 0.8 + 0.14);
float Body = Shape * (0.16 + 0.6 * N * N * 1.6 + Threads * 0.9 * Detail) * Ends * Whole * Fade * Meet;
// Only the brightest threads turn white; the rest keeps its colour.
float White = pow(saturate(Body - 0.12), 2.0) * Hot;
// Divided by the eye's exposure: just as bright on the screen in a dark alley as in the sun.
float3 Soft = Tint * Body + White * float3(0.75, 0.9, 1.0);
// Inked (Ink 1), as energy is drawn in a comic: three flat tones with hard edges. A white-hot heart, a body of pure
// colour and a dark line round it that covers what is behind.
// The dark line is where the shape itself is thin (its rim), not where it is fading: a fading shape keeps its colour.
float Line = step(0.05, Body);
float Mid = step(0.2, Body / max(Fade, 0.001));
float Heart = step(0.5, Body) * saturate(Hot);
float3 Flat = lerp(Tint * (1.15 * Mid) + 0.02 * Mid, float3(0.82, 0.94, 1.0) * 1.6, Heart);
// (The blend adds the light whatever the cover is, so thinning has to dim it as well.)
float3 Light = lerp(Soft, Flat * Thin, Ink) * Strength / max(Exposure, 0.0001);
return float4(Light, lerp(saturate(Body * Cover), Line * lerp(0.88, 1.0, Mid) * Thin, Ink));
'''
# ---- the flash: a round glow with rays, always turned to the viewer ----
FLARE = '''
float2 P = (UV - 0.5) * 2.0;
float R = length(P);
float A = atan2(P.y, P.x);
float Rays = pow(abs(sin(A * 3.0 + Turn)), 14.0) * 0.6 + pow(abs(sin(A * 5.0 - Turn * 1.7 + 1.0)), 24.0) * 0.45;
float Glow = exp(-R * R * 14.0) * 1.4 + exp(-R * 5.0) * 0.5 + Rays * exp(-R * 4.2) * RayAmount;
float Body = Glow * saturate(1.0 - R) * Fade * Meet;
float White = pow(saturate(Body - 0.25), 2.0) * Hot;
float3 Soft = Tint * Body + White * float3(0.75, 0.9, 1.0);
float Line = step(0.07, Body);
float Mid = step(0.2, Body);
float Heart = step(0.55, Body) * saturate(Hot);
float3 Flat = lerp(Tint * (1.15 * Mid) + 0.02 * Mid, float3(0.82, 0.94, 1.0) * 1.6, Heart);
return float4(lerp(Soft, Flat, Ink) * Strength / max(Exposure, 0.0001), lerp(saturate(Body * Cover), Line * lerp(0.88, 1.0, Mid), Ink));
'''
# ---- flat ink: one tone, no shading at all (crackle dots, the black behind a flash) ----
INK = '''
return float4(Tint * Strength * Fade / max(Exposure, 0.0001), saturate(Cover * Fade * Meet));
'''


def material(name, code, scalars, with_view):
    path = DST + '/' + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, DST, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    # Adds light, but can also cover what is behind it: a pure glow would vanish against a sunlit wall.
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_ALPHA_COMPOSITE)
    mat.set_editor_property('two_sided', True)
    mat.set_editor_property('used_with_instanced_static_meshes', True)
    node = mel.create_material_expression(mat, u.MaterialExpressionCustom, -400, 0)
    node.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT4)
    node.set_editor_property('description', name)
    node.set_editor_property('code', code.strip())
    sources = [('UV', mel.create_material_expression(mat, u.MaterialExpressionTextureCoordinate, -1000, -400))]
    sources.append(('Exposure', mel.create_material_expression(mat, u.MaterialExpressionEyeAdaptation, -1000, -500)))
    meet = mel.create_material_expression(mat, u.MaterialExpressionDepthFade, -1000, -600)  # no hard line where it cuts into a wall
    meet.set_editor_property('fade_distance_default', 40.0)
    sources.append(('Meet', meet))
    if with_view:
        sources.append(('Normal', mel.create_material_expression(mat, u.MaterialExpressionVertexNormalWS, -1000, -300)))
        sources.append(('Eye', mel.create_material_expression(mat, u.MaterialExpressionCameraVectorWS, -1000, -200)))
        sources.append(('Clock', mel.create_material_expression(mat, u.MaterialExpressionTime, -1000, -100)))
    tint = mel.create_material_expression(mat, u.MaterialExpressionVectorParameter, -1000, 0)
    tint.set_editor_property('parameter_name', 'Tint')
    tint.set_editor_property('default_value', u.LinearColor(0.1, 0.45, 1.0, 1.0))
    sources.append(('Tint', tint))
    for i, (key, value) in enumerate(scalars.items()):
        p = mel.create_material_expression(mat, u.MaterialExpressionScalarParameter, -1000, 200 + 90 * i)
        p.set_editor_property('parameter_name', key)
        p.set_editor_property('default_value', value)
        sources.append((key, p))
    pins = []
    for key, _ in sources:
        pin = u.CustomInput()
        pin.set_editor_property('input_name', key)
        pins.append(pin)
    node.set_editor_property('inputs', pins)
    ok = [mel.connect_material_expressions(src, '', node, key) for key, src in sources]
    for x, (r, g, b, a, prop) in enumerate(((True, True, True, False, u.MaterialProperty.MP_EMISSIVE_COLOR), (False, False, False, True, u.MaterialProperty.MP_OPACITY))):
        mask = mel.create_material_expression(mat, u.MaterialExpressionComponentMask, -100, 200 * x)
        for c, v in zip('rgba', (r, g, b, a)):
            mask.set_editor_property(c, v)
        ok.append(mel.connect_material_expressions(node, '', mask, ''))
        ok.append(mel.connect_material_property(mask, '', prop))
    mel.recompile_material(mat)
    u.log_warning('PWENERGY %s connected %s saved %s' % (name, all(ok), eal.save_asset(path, False)))
    return mat


energy = material('M_PW_Energy', ENERGY, dict(Strength=4, Hot=1, Fade=1, Cover=0.45, Rim=0, Detail=1, Dissolve=-0.2, Flow=1.5, AlongCount=4, AcrossCount=6, SoftEnds=0, StartSoft=0.2, EndSoft=0.2, Ink=0, Thin=1), True)
material('M_PW_Flare', FLARE, dict(Strength=4, Hot=1, Fade=1, Cover=0.4, Turn=0, RayAmount=1, Ink=0), False)
material('M_PW_Ink', INK, dict(Strength=4, Fade=1, Cover=1), False)

# ---- the shapes ----
for file in sorted(os.listdir(SRC)):
    if not file.endswith('.obj'):
        continue
    name = 'SM_' + file[:-4]
    task = u.AssetImportTask()
    task.filename = os.path.join(SRC, file)
    task.destination_path = DST
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = None
    for path in task.get_editor_property('imported_object_paths'):
        got = u.load_asset(path)
        if isinstance(got, u.StaticMesh):
            mesh = got
    if not mesh:
        u.log_error('PWENERGY not imported: ' + file)
        continue
    if mesh.get_name() != name:
        if eal.does_asset_exist(DST + '/' + name):
            eal.delete_asset(DST + '/' + name)
        eal.rename_asset(mesh.get_path_name().split('.')[0], DST + '/' + name)
        mesh = u.load_asset(DST + '/' + name)
    mesh.set_material(0, energy)
    nanite = mesh.get_editor_property('nanite_settings')  # (only for solid things: it would thin these out)
    nanite.set_editor_property('enabled', False)
    mesh.set_editor_property('nanite_settings', nanite)
    box = mesh.get_bounding_box()
    u.log_warning('PWENERGY %s saved %s: %s to %s, %d corners' % (name, eal.save_asset(DST + '/' + name, False), box.min.to_tuple(), box.max.to_tuple(), mesh.get_num_vertices(0) if hasattr(mesh, 'get_num_vertices') else -1))
u.log_warning('PWENERGY folder: ' + ' '.join(a.split('/')[-1] for a in eal.list_assets(DST)))
