# Brings the zones' gates in Art/Gates into the game (Content/PW/Zones/Gates/SM_Gate<zone>_<Pad or Crown>_<paint>) and
# makes the one paint they all wear, M_PW_GateSurface: ice, porcelain, sandstone, black stone, chrome, split rock, shell
# and metal, each drawn by the maths below (no picture is used). All of it is our own work, so it is kept in git.
# Run from the project folder after changing Tools/make_gates_blender.py or this file:
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/import_gates.py -EnablePlugins=PythonScriptPlugin
# What it did is written to Saved/gates_report.txt; the last line says DONE when nothing is missing.
import os
import unreal as u

ROOT = u.Paths.convert_relative_path_to_full(u.Paths.project_dir())
SRC = os.path.join(ROOT, 'Art', 'Gates')
DST = '/Game/PW/Zones/Gates'
eal = u.EditorAssetLibrary
mel = u.MaterialEditingLibrary
lines, wrong = [], 0


def say(text, bad=False):
    global wrong
    wrong += bad
    lines.append(('WRONG: ' if bad else '') + text)
    (u.log_error if bad else u.log_warning)('PWGATES ' + text)


# ---- the paint ----
# Kind: 0 light, 1 ice, 2 porcelain, 3 sandstone, 4 polished black stone, 5 chrome, 6 split rock, 7 shell, 8 worn metal.
# P is the spot on the model itself in metres, so the pattern stays on a crown that turns.
SHARED = '''
struct FPWGate
{
	float Hash(float3 p) { p = frac(p * 0.3183099 + 0.1); p *= 17.0; return frac(p.x * p.y * p.z * (p.x + p.y + p.z)); }
	float Noise(float3 p)
	{
		float3 i = floor(p); float3 f = frac(p); f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(lerp(Hash(i), Hash(i + float3(1, 0, 0)), f.x), lerp(Hash(i + float3(0, 1, 0)), Hash(i + float3(1, 1, 0)), f.x), f.y),
			lerp(lerp(Hash(i + float3(0, 0, 1)), Hash(i + float3(1, 0, 1)), f.x), lerp(Hash(i + float3(0, 1, 1)), Hash(i + float3(1, 1, 1)), f.x), f.y), f.z);
	}
	float Fbm(float3 p)
	{
		float a = 0.5; float s = 0.0;
		for (int i = 0; i < 4; ++i) { s += a * Noise(p); p = p * 2.03 + 17.0; a *= 0.5; }
		return s;
	}
	// How far a spot is from the nearest break between two pieces.
	float Break(float3 p)
	{
		float3 c = floor(p); float A = 9.0; float B = 9.0;
		for (int x = -1; x <= 1; ++x) { for (int y = -1; y <= 1; ++y) { for (int z = -1; z <= 1; ++z)
		{
			float3 n = c + float3(x, y, z);
			float d = length(n + float3(Hash(n), Hash(n + 31.7), Hash(n + 57.1)) - p);
			if (d < A) { B = A; A = d; } else if (d < B) { B = d; }
		} } }
		return B - A;
	}
	// The split rock's lit breaks: only here and there, and wavering.
	float Split(float3 p)
	{
		float3 q = p * 1.7 + (Fbm(p * 2.0) - 0.5) * 0.9;
		return smoothstep(0.07, 0.0, Break(q)) * smoothstep(0.46, 0.60, Fbm(p * 0.8 + 9.0));
	}
	// Bands laid down one over another, as in sandstone.
	float Beds(float3 p) { return Fbm(float3(p.xy * 0.6, p.z * 9.0)); }
};
FPWGate S;
'''

PAINT = SHARED + '''
float3 C = Paint; float R = Rough;
float Big = S.Fbm(P * 0.9); float Fine = S.Fbm(P * 11.0);
if (Kind > 0.5 && Kind < 1.5)
{
	// Clouded in places, clear and darker in others, with white frost on what faces up.
	C *= lerp(0.55, 1.25, smoothstep(0.25, 0.7, Big)); R += smoothstep(0.45, 0.7, Fine) * 0.25;
	float Frost = smoothstep(0.35, 0.9, N.z) * smoothstep(0.3, 0.6, Fine);
	C = lerp(C, float3(0.85, 0.92, 0.97), Frost * 0.7); R = lerp(R, 0.75, Frost);
}
else if (Kind < 2.5 && Kind > 1.5) { C *= 0.96 + 0.06 * Big; }
else if (Kind < 3.5 && Kind > 2.5) { C *= 0.62 + 0.55 * S.Beds(P) + 0.25 * Fine; R -= Fine * 0.08; }
else if (Kind < 4.5 && Kind > 3.5)
{
	// Veins of gold dust in the black.
	float Vein = smoothstep(0.02, 0.0, abs(S.Fbm(P * 1.6 + 5.0) - 0.47)) * smoothstep(0.4, 0.6, Fine);
	C = lerp(C * (0.7 + 0.7 * Big), float3(0.62, 0.36, 0.12), Vein * 0.7);
}
else if (Kind < 5.5 && Kind > 4.5) { R += smoothstep(0.5, 0.8, S.Fbm(P * float3(3.0, 3.0, 14.0))) * 0.2; }
else if (Kind < 6.5 && Kind > 5.5) { C *= 0.5 + 0.55 * S.Beds(P * 0.5) + 0.45 * Fine; C *= 1.0 - 0.6 * S.Split(P); }
else if (Kind < 7.5 && Kind > 6.5)
{
	// Mother of pearl: the colour slides from sea green to rose as it turns from the eye.
	float f = 1.0 - saturate(abs(dot(N, V)));
	float w = f * 2.2 + Big * 1.4;
	C = lerp(C, C * 0.5 + 0.35 * (0.5 + 0.5 * cos(6.2831853 * (w + float3(0.0, 0.33, 0.67)))), 0.35 + 0.4 * f);
}
else if (Kind > 7.5) { float Worn = smoothstep(0.42, 0.68, S.Fbm(P * 3.0)); C *= lerp(1.12, 0.45, Worn); R += Worn * 0.28; }
return float4(C, saturate(R));
'''

SHINE = SHARED + '''
float f = 1.0 - saturate(abs(dot(N, V)));
if (Kind < 0.5) { return Light * Glow * (0.88 + 0.12 * sin(T * 1.6 + P.z * 1.5)); }
if (Kind < 1.5) { return Light * Glow * (f * f * 0.55 + smoothstep(0.05, 0.0, S.Break(P * 1.3)) * 0.35 * S.Fbm(P * 1.1)); }
if (Kind > 5.5 && Kind < 6.5) { return Light * Glow * S.Split(P) * (3.0 + 1.2 * sin(T * 0.9 + S.Noise(P * 0.7) * 9.0)); }
if (Kind > 6.5 && Kind < 7.5) { return Light * Glow * f * f * f * 0.35; }
return float3(0.0, 0.0, 0.0);
'''

BUMP = SHARED + '''
// How rough to the touch, in centimetres, bent into the normal from how the height changes across the screen.
float H = 0.0;
if (Kind > 2.5 && Kind < 3.5) { H = S.Beds(P) * 2.4 + S.Fbm(P * 14.0) * 0.7; }
else if (Kind > 5.5 && Kind < 6.5) { H = S.Fbm(P * 4.0) * 5.0 + S.Fbm(P * 16.0) * 0.8 - S.Split(P) * 2.5; }
else if (Kind > 0.5 && Kind < 1.5) { H = S.Fbm(P * 3.0) * 1.2; }
float3 Dx = ddx(WP); float3 Dy = ddy(WP);
float3 Rx = cross(Dy, N); float3 Ry = cross(N, Dx);
float Det = dot(Dx, Rx);
float3 G = sign(Det) * (ddx(H) * Rx + ddy(H) * Ry);
return normalize(max(abs(Det), 0.00001) * N - G);
'''


def paint():
    path = DST + '/M_PW_GateSurface'
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset('M_PW_GateSurface', DST, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('tangent_space_normal', False)
    pin = {}
    make = lambda kind, y: mel.create_material_expression(mat, kind, -1200, y)
    pin['WP'] = make(u.MaterialExpressionWorldPosition, 0)
    local = make(u.MaterialExpressionTransformPosition, 120)
    local.set_editor_property('transform_source_type', u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    local.set_editor_property('transform_type', u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    metres = make(u.MaterialExpressionMultiply, 240)
    metres.set_editor_property('const_b', 0.01)
    pin['P'] = metres
    pin['N'] = make(u.MaterialExpressionVertexNormalWS, 360)
    pin['V'] = make(u.MaterialExpressionCameraVectorWS, 480)
    pin['T'] = make(u.MaterialExpressionTime, 600)
    for i, (name, value) in enumerate((('Kind', 0.0), ('Rough', 0.5), ('Metal', 0.0), ('Glow', 0.0))):
        pin[name] = make(u.MaterialExpressionScalarParameter, 720 + i * 120)
        pin[name].set_editor_property('parameter_name', name)
        pin[name].set_editor_property('default_value', value)
    for i, (name, called) in enumerate((('Paint', 'Color'), ('Light', 'Tint'))):
        pin[name] = make(u.MaterialExpressionVectorParameter, 1200 + i * 200)
        pin[name].set_editor_property('parameter_name', called)
        pin[name].set_editor_property('default_value', u.LinearColor(0.5, 0.5, 0.5, 1.0))
    ok = [mel.connect_material_expressions(pin['WP'], '', local, ''), mel.connect_material_expressions(local, '', metres, 'A')]

    def custom(code, kind, names, y, title):
        node = mel.create_material_expression(mat, u.MaterialExpressionCustom, -600, y)
        node.set_editor_property('code', code.strip())
        node.set_editor_property('output_type', kind)
        node.set_editor_property('description', title)
        pins = []
        for name in names:
            one = u.CustomInput()
            one.set_editor_property('input_name', name)
            pins.append(one)
        node.set_editor_property('inputs', pins)
        for name in names:
            ok.append(mel.connect_material_expressions(pin[name], '', node, name))
        return node

    coat = custom(PAINT, u.CustomMaterialOutputType.CMOT_FLOAT4, ['P', 'N', 'V', 'Kind', 'Rough', 'Paint'], 0, 'PWGatePaint')
    shine = custom(SHINE, u.CustomMaterialOutputType.CMOT_FLOAT3, ['P', 'N', 'V', 'T', 'Kind', 'Glow', 'Light'], 300, 'PWGateShine')
    bump = custom(BUMP, u.CustomMaterialOutputType.CMOT_FLOAT3, ['WP', 'P', 'N', 'Kind'], 600, 'PWGateBump')
    masks = []
    for y, wanted in ((0, 'rgb'), (150, 'a')):
        m = mel.create_material_expression(mat, u.MaterialExpressionComponentMask, -300, y)
        for c in 'rgba':
            m.set_editor_property(c, c in wanted)
        ok.append(mel.connect_material_expressions(coat, '', m, ''))
        masks.append(m)
    P = u.MaterialProperty
    ok += [mel.connect_material_property(masks[0], '', P.MP_BASE_COLOR), mel.connect_material_property(masks[1], '', P.MP_ROUGHNESS),
           mel.connect_material_property(pin['Metal'], '', P.MP_METALLIC), mel.connect_material_property(shine, '', P.MP_EMISSIVE_COLOR),
           mel.connect_material_property(bump, '', P.MP_NORMAL)]
    mel.recompile_material(mat)
    saved = eal.save_asset(path, only_if_is_dirty=False)
    say('the paint: %d of %d wires, saved %s' % (sum(map(bool, ok)), len(ok), saved), not (all(ok) and saved))
    return mat


# ---- the shapes ----
def shape(file, mat):
    name = 'SM_Gate' + file[:-4]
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
        say('not imported: ' + file, True)
        return
    if mesh.get_name() != name:
        if eal.does_asset_exist(DST + '/' + name):
            eal.delete_asset(DST + '/' + name)
        eal.rename_asset(mesh.get_path_name().split('.')[0], DST + '/' + name)
        mesh = u.load_asset(DST + '/' + name)
    mesh.set_material(0, mat)
    nanite = mesh.get_editor_property('nanite_settings')
    nanite.set_editor_property('enabled', False)
    mesh.set_editor_property('nanite_settings', nanite)
    box = mesh.get_bounding_box()
    # The rules at the top of make_gates_blender.py, asked of what really arrived: it also shows a model lying on its side.
    crown = '_Crown_' in file
    fits = max(-box.min.x, -box.min.y, box.max.x, box.max.y) < (590 if crown else 310) and (box.min.z > 245 if crown else 35 < box.max.z < 42)
    saved = eal.save_asset(DST + '/' + name, False)
    say('%s: %s to %s%s' % (name, [round(v) for v in box.min.to_tuple()], [round(v) for v in box.max.to_tuple()], '' if fits else ' - not where it should be'), not (fits and saved))


try:
    coat = paint()
    files = sorted(f for f in os.listdir(SRC) if f.endswith('.obj'))
    for one in files:
        shape(one, coat)
    say('%d shapes' % len(files), len(files) < 41)
except Exception as e:
    say('stopped: %r' % e, True)
lines.append('DONE, all there' if not wrong else 'NOT DONE: %d things wrong' % wrong)
with open(os.path.join(ROOT, 'Saved', 'gates_report.txt'), 'w') as out:
    out.write('\n'.join(lines) + '\n')
u.log_warning('PWGATES ' + lines[-1])
