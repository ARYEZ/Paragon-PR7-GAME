# Makes Content/PW/Zones/M_PW_ZoneSurface: the brick, concrete, gravel, planks and steel that zones built by code are
# made of. Every pattern is drawn by the maths below in world space (so a box of any size gets bricks of the right
# size), not from anyone's picture, so it belongs to the game and is kept in git.
# Run from the project folder (only needed after changing this file):
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=Tools/make_zone_materials.py -EnablePlugins=PythonScriptPlugin
import unreal

PKG = '/Game/PW/Zones'
NAME = 'M_PW_ZoneSurface'
mel = unreal.MaterialEditingLibrary

# Kind: 0 plain, 1 concrete slabs, 2 brick, 3 corrugated sheet, 4 planks, 5 gravel, 6 plate steel, 7 roof slates,
# 8 a brick front with rows of windows.
# Surf() answers height (x), how light the paint is (y), roughness (z) and how much is mortar or dirt (w; 2 = glass).
SHARED = '''
struct FPWSurf
{
	float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
	float Noise(float2 p)
	{
		float2 i = floor(p); float2 f = frac(p); f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
	}
	float Fbm(float2 p)
	{
		float a = 0.5; float s = 0.0;
		for (int i = 0; i < 4; ++i) { s += a * Noise(p); p = p * 2.03 + 17.0; a *= 0.5; }
		return s;
	}
	float4 Surf(float2 uv, float kind)
	{
		float Wear = Fbm(uv * 0.35);
		float Grit = Fbm(uv * 9.0);
		if (kind < 0.5)
		{
			return float4(0.5 + Grit * 0.05, 0.9 + Wear * 0.2, 0.8, 0.0);
		}
		if (kind < 1.5)
		{
			float2 g = abs(frac(uv / 2.5) - 0.5);
			float Joint = smoothstep(0.492, 0.499, max(g.x, g.y));
			float Slab = Hash(floor(uv / 2.5));
			float Crack = smoothstep(0.035, 0.0, abs(Noise(uv * 0.9) - 0.5)) * step(0.6, Slab);
			return float4(1.0 - Joint * 0.8 - Crack * 0.5 + Grit * 0.12, 0.72 + Slab * 0.16 + Wear * 0.3 + Grit * 0.12, 0.9 - Wear * 0.15, saturate(Joint + Crack * 0.7));
		}
		if (kind < 2.5)
		{
			float2 q = uv / float2(0.46, 0.15);
			float Row = floor(q.y);
			q.x += 0.5 * fmod(abs(Row), 2.0);
			float2 f = frac(q);
			float2 e = min(f, 1.0 - f) * float2(0.46, 0.15);
			float Mortar = 1.0 - smoothstep(0.006, 0.016, min(e.x, e.y));
			float Brick = Hash(float2(floor(q.x), Row));
			float Soot = smoothstep(0.35, 0.75, Fbm(uv * float2(0.5, 0.12)));
			return float4((1.0 - Mortar) * (0.75 + Grit * 0.25), (0.62 + Brick * 0.5 + Grit * 0.15) * (1.0 - Soot * 0.3), 0.88, Mortar);
		}
		if (kind < 3.5)
		{
			float Wave = 0.5 + 0.5 * sin(uv.x * 6.2831853 / 0.19);
			float2 s = abs(frac(uv / float2(1.9, 3.0)) - 0.5);
			float Seam = smoothstep(0.49, 0.498, max(s.x, s.y));
			float Rust = smoothstep(0.5, 0.8, Fbm(uv * float2(1.6, 0.3)) + Seam * 0.2);
			return float4(Wave - Seam * 0.3, 0.75 + Wave * 0.3 - Seam * 0.25 + Wear * 0.15, 0.42 + Rust * 0.4, Rust * 0.75);
		}
		if (kind < 4.5)
		{
			float Board = floor(uv.y / 0.22);
			float Along = uv.x + Hash(float2(Board, 3.0)) * 3.0;
			float2 f = float2(frac(Along / 3.2) * 3.2, frac(uv.y / 0.22) * 0.22);
			float Gap = 1.0 - smoothstep(0.004, 0.012, min(min(f.y, 0.22 - f.y), min(f.x, 3.2 - f.x)));
			float Tone = Hash(float2(Board, floor(Along / 3.2)));
			float Grain = Fbm(float2(uv.x * 2.0, uv.y * 45.0) + Tone * 30.0);
			return float4((1.0 - Gap) * (0.8 + Grain * 0.2), 0.62 + Tone * 0.4 + Grain * 0.3 + Wear * 0.15, 0.82, Gap * 0.9);
		}
		if (kind < 5.5)
		{
			float2 q = uv / 0.05;
			float2 c = floor(q);
			float F1 = 9.0; float Tone = 0.0;
			for (int y = -1; y <= 1; ++y)
			{
				for (int x = -1; x <= 1; ++x)
				{
					float2 n = c + float2(x, y);
					float2 j = float2(Hash(n), Hash(n + 31.7));
					float d = length(q - n - j);
					if (d < F1) { F1 = d; Tone = Hash(n + 7.3); }
				}
			}
			float Oil = smoothstep(0.55, 0.8, Fbm(uv * 0.22 + 40.0));
			return float4(1.0 - F1, (0.55 + Tone * 0.6) * (0.75 + Wear * 0.5) * (1.0 - Oil * 0.45), 0.93 - Oil * 0.3, smoothstep(0.55, 0.9, F1) * 0.8);
		}
		if (kind < 6.5)
		{
			float2 s = abs(frac(uv / 1.2) - 0.5);
			float Seam = smoothstep(0.488, 0.497, max(s.x, s.y));
			float2 r = frac(uv / 0.2) - 0.5;
			float Rivet = (1.0 - smoothstep(0.06, 0.1, length(r))) * step(0.4, max(s.x, s.y));
			float Scuff = smoothstep(0.5, 0.85, Fbm(uv * float2(3.0, 0.8)));
			return float4(0.5 - Seam * 0.5 + Rivet * 0.5, 0.85 + Wear * 0.25 - Seam * 0.3 + Rivet * 0.1, 0.45 + Scuff * 0.3, Scuff * 0.45);
		}
		if (kind > 7.5)
		{
			// Tall factory windows in a brick front: a pane every few metres, glazing bars, a stone sill.
			float2 w = float2(frac(uv.x / 3.4) * 3.4, frac(uv.y / 4.2) * 4.2);
			if (w.x > 1.0 && w.x < 2.4 && w.y > 1.5 && w.y < 3.7 && uv.y > 1.0)
			{
				float2 b = abs(frac(float2(w.x - 1.0, w.y - 1.5) / float2(0.467, 0.55)) - 0.5);
				float Bar = smoothstep(0.44, 0.47, max(b.x, b.y));
				float Lit = step(0.8, Hash(floor(uv / float2(3.4, 4.2))));
				return float4(0.2 + Bar * 0.3, 0.4 + Lit * 3.0 + Bar, 0.15 + Bar * 0.5, 2.0);
			}
			float2 q = uv / float2(0.46, 0.15);
			float BRow = floor(q.y);
			q.x += 0.5 * fmod(abs(BRow), 2.0);
			float2 f = frac(q);
			float2 e = min(f, 1.0 - f) * float2(0.46, 0.15);
			float Mortar = 1.0 - smoothstep(0.006, 0.016, min(e.x, e.y));
			float Brick = Hash(float2(floor(q.x), BRow));
			float Soot = smoothstep(0.35, 0.75, Fbm(uv * float2(0.5, 0.12)));
			return float4((1.0 - Mortar) * (0.75 + Grit * 0.25), (0.62 + Brick * 0.5 + Grit * 0.15) * (1.0 - Soot * 0.3), 0.88, Mortar);
		}
		float Row = floor(uv.y / 0.28);
		float u = uv.x / 0.42 + 0.5 * fmod(abs(Row), 2.0);
		float Edge = 1.0 - smoothstep(0.01, 0.03, min(frac(u), 1.0 - frac(u)) * 0.42);
		float Lap = frac(uv.y / 0.28);
		float Tone = Hash(float2(floor(u), Row));
		return float4(Lap * 0.9 - Edge * 0.4, 0.7 + Tone * 0.35 + Lap * 0.2 + Wear * 0.15, 0.6 + Tone * 0.2, max(Edge, smoothstep(0.08, 0.0, Lap)) * 0.7);
	}
	// The flat way to look at a face: across it and up it, in metres.
	void Plane(float3 wp, float3 n, out float2 uv, out float3 ax, out float3 ay)
	{
		float3 a = abs(n);
		if (a.z >= a.x && a.z >= a.y) { uv = wp.xy; ax = float3(1, 0, 0); ay = float3(0, 1, 0); }
		else if (a.x >= a.y) { uv = wp.yz; ax = float3(0, 1, 0); ay = float3(0, 0, 1); }
		else { uv = wp.xz; ax = float3(1, 0, 0); ay = float3(0, 0, 1); }
		uv *= 0.01;
	}
};
FPWSurf S;
float2 uv; float3 ax; float3 ay;
S.Plane(WP, N, uv, ax, ay);
'''

PAINT = SHARED + '''
float4 A = S.Surf(uv, Kind);
// Mortar, rust and dirt pull the paint toward a dull grey-brown.
float3 Dirt = Kind > 2.5 && Kind < 3.5 ? float3(0.23, 0.1, 0.045) : ((Kind > 1.5 && Kind < 2.5) || Kind > 7.5 ? float3(0.42, 0.4, 0.37) : float3(0.07, 0.065, 0.06));
if (A.w > 1.5) { return float4(float3(0.016, 0.022, 0.03) * A.y, A.z); }
return float4(lerp(Paint * A.y, Dirt, A.w), A.z);
'''

BUMP = SHARED + '''
float E = 0.004;
float H0 = S.Surf(uv, Kind).x;
float Hx = S.Surf(uv + float2(E, 0), Kind).x;
float Hy = S.Surf(uv + float2(0, E), Kind).x;
// How deep the pattern is cut, in metres, for each kind.
float Deep = Kind < 0.5 ? 0.0005 : (Kind < 1.5 ? 0.004 : (Kind < 2.5 ? 0.006 : (Kind < 3.5 ? 0.022 : (Kind < 4.5 ? 0.005 : (Kind < 5.5 ? 0.007 : (Kind < 6.5 ? 0.004 : (Kind < 7.5 ? 0.012 : 0.006)))))));
return normalize(N - ((Hx - H0) * ax + (Hy - H0) * ay) * (Deep / E));
'''


def custom(mat, code, out_type, names, x, y):
    node = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property('code', code.strip())
    node.set_editor_property('output_type', out_type)
    pins = []
    for name in names:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    node.set_editor_property('inputs', pins)
    return node


path = PKG + '/' + NAME
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PKG, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('tangent_space_normal', False)

wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1300, 0)
nrm = mel.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -1300, 200)
kind = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1300, 400)
kind.set_editor_property('parameter_name', 'Kind')
kind.set_editor_property('default_value', 0.0)
color = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -1300, 550)
color.set_editor_property('parameter_name', 'Color')
color.set_editor_property('default_value', unreal.LinearColor(0.3, 0.3, 0.3, 1.0))
metal = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 500)
metal.set_editor_property('parameter_name', 'Metal')
metal.set_editor_property('default_value', 0.0)
glow = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 650)
glow.set_editor_property('parameter_name', 'Glow')
glow.set_editor_property('default_value', 0.0)

paint = custom(mat, PAINT, unreal.CustomMaterialOutputType.CMOT_FLOAT4, ['WP', 'N', 'Kind', 'Paint'], -900, 0)
paint.set_editor_property('description', 'PWZonePaint')
bump = custom(mat, BUMP, unreal.CustomMaterialOutputType.CMOT_FLOAT3, ['WP', 'N', 'Kind'], -900, 300)
bump.set_editor_property('description', 'PWZoneBump')
rgb = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -550, 0)
rgb.set_editor_property('r', True)
rgb.set_editor_property('g', True)
rgb.set_editor_property('b', True)
rgb.set_editor_property('a', False)
rough = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -550, 150)
rough.set_editor_property('r', False)
rough.set_editor_property('g', False)
rough.set_editor_property('b', False)
rough.set_editor_property('a', True)
lit = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 600)

ok = [
    mel.connect_material_expressions(wp, '', paint, 'WP'),
    mel.connect_material_expressions(nrm, '', paint, 'N'),
    mel.connect_material_expressions(kind, '', paint, 'Kind'),
    mel.connect_material_expressions(color, '', paint, 'Paint'),
    mel.connect_material_expressions(wp, '', bump, 'WP'),
    mel.connect_material_expressions(nrm, '', bump, 'N'),
    mel.connect_material_expressions(kind, '', bump, 'Kind'),
    mel.connect_material_expressions(paint, '', rgb, ''),
    mel.connect_material_expressions(paint, '', rough, ''),
    mel.connect_material_expressions(color, '', lit, 'A'),
    mel.connect_material_expressions(glow, '', lit, 'B'),
    mel.connect_material_property(rgb, '', unreal.MaterialProperty.MP_BASE_COLOR),
    mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS),
    mel.connect_material_property(metal, '', unreal.MaterialProperty.MP_METALLIC),
    mel.connect_material_property(bump, '', unreal.MaterialProperty.MP_NORMAL),
    mel.connect_material_property(lit, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)]
mel.recompile_material(mat)
unreal.log_warning('PWZONESURFACE connected %s saved %s' % (ok, unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)))
