# Makes Content/PW/Zones/M_PW_Water: the game's own water. Ripples, banks and foam are drawn by the maths below, not from
# anyone's picture, so it belongs to the game and is kept in git. It is worn by flat pieces laid end to end along a line
# (APWZoneBuilder::Ribbon): each is told the cut across the water at its two ends, and shows only what lies between them,
# so neighbours meet without a seam and ripples keep their size however long or wide the water is.
# Run from the project folder (only needed after changing this file):
#   UnrealEditor-Cmd.exe ParagonWorld.uproject -run=pythonscript -script=<full path>/Tools/make_water_material.py -EnablePlugins=PythonScriptPlugin
# The log line that starts with PWWATER must end in "all there".

# (Keep to what HLSL and GLSL share: the same maths can then be drawn outside the engine, to look at before it is built.)
SHARED = '''
	float Hash(float2 p) { p = frac(p * float2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x); }
	// Noise (x) and its slope (yz).
	float3 Noise(float2 p)
	{
		float2 i = floor(p); float2 f = p - i;
		float2 w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0); float2 d = 30.0 * f * f * (f * (f - 2.0) + 1.0);
		float a = Hash(i); float b = Hash(i + float2(1.0, 0.0)); float c = Hash(i + float2(0.0, 1.0)); float e = Hash(i + float2(1.0, 1.0));
		float k = a - b - c + e;
		return float3(a + (b - a) * w.x + (c - a) * w.y + k * w.x * w.y, d.x * ((b - a) + k * w.y), d.y * ((c - a) + k * w.x));
	}
	// One set of crests: the slope of rounded ridges, laid at an angle, longer than they are wide.
	float2 Crests(float2 p, float2 turn, float size, float stretch)
	{
		float2 q = float2(p.x * turn.x + p.y * turn.y, (p.y * turn.x - p.x * turn.y) / stretch) / size;
		float3 n = Noise(q); float r = 2.0 * n.x - 1.0;
		float2 g = -n.yz * r / sqrt(r * r + 0.06); g.y /= stretch;
		return float2(g.x * turn.x - g.y * turn.y, g.x * turn.y + g.y * turn.x);
	}
'''

MAIN = '''
float2 p = WP.xy;
// Where this spot is along the water and across it. A cut is: x, y, heading, half the width there.
float2 dA = float2(cos(CutA.z), sin(CutA.z)); float2 dB = float2(cos(CutB.z), sin(CutB.z));
float a = dot(p - CutA.xy, dA); float b = dot(CutB.xy - p, dB);
float u = saturate(a / max(a + b, 0.01));
float u2 = u * u; float u3 = u2 * u;
float2 mid = (2.0 * u3 - 3.0 * u2 + 1.0) * CutA.xy + (u3 - 2.0 * u2 + u) * Run.y * dA + (u3 - u2) * Run.y * dB + (3.0 * u2 - 2.0 * u3) * CutB.xy;
float2 dir = normalize(lerp(dA, dB, u)); float2 side = float2(-dir.y, dir.x);
float across = dot(p - mid, side);
float2 q = float2(Run.x + u * Run.y, across);
// How far in from the bank, which wanders.
float Shore = lerp(CutA.w, CutB.w, u) - abs(across) + (W.Noise(p / 430.0).x - 0.5) * 300.0 + (W.Noise(p / 120.0 + 7.0).x - 0.5) * 80.0;
Mask = (a >= 0.0 && b > 0.0 && Shore > 0.0) ? 1.0 : 0.0;
// How far the ground, or whatever stands in the water, is below the surface.
float Gap = max(SD / max(PD, 1.0) - 1.0, 0.0) * abs(Cam.z - WP.z);
// Ripples, sized in centimetres. The flow carries them; the small ones go their own way as well. Far off, the small ones are left out.
float2 f = q - float2(Run.z * T, 0.0);
float Near = saturate(1.0 - PD / 6000.0); float Mid = saturate(1.0 - PD / 22000.0);
float Calm = smoothstep(0.0, 160.0, Shore);
float2 bend = (float2(W.Noise(f / 310.0).x, W.Noise(f / 310.0 + 31.0).x) - 0.5) * 120.0;
float2 g = W.Crests(f + bend + float2(T * 14.0, T * 9.0), float2(0.94, 0.34), 170.0, 2.2) * 0.075;
g += W.Crests(f - bend + float2(-T * 11.0, T * 17.0), float2(0.77, -0.64), 105.0, 1.9) * 0.075 * (0.35 + 0.65 * Mid);
g += W.Crests(f + bend * 0.6 + float2(T * 19.0, -T * 12.0), float2(0.45, 0.89), 46.0, 1.7) * 0.085 * Mid;
g += W.Crests(f + float2(-T * 16.0, -T * 13.0), float2(0.99, -0.14), 19.0, 1.5) * 0.06 * Near;
g *= Run.w * lerp(0.45, 1.0, Calm);
float2 gw = dir * g.x + side * g.y;
Normal = normalize(float3(-gw, 1.0));
// Foam: a broken line at the bank and round what stands in the water, and thin streaks down the middle.
float Break = W.Noise(f / float2(60.0, 34.0)).x * 0.6 + W.Noise(f / float2(21.0, 15.0) + 5.0).x * 0.4;
float Lap = 26.0 + 16.0 * sin(T * 0.9 + W.Noise(p / 260.0).x * 9.0);
float Edge = 1.0 - smoothstep(0.0, Lap, Shore);
float Round = 1.0 - smoothstep(0.5, 4.5, Gap);
float2 v = f + bend * float2(1.5, 1.1);
float Streak = smoothstep(0.58, 0.9, W.Noise(v / float2(520.0, 130.0) + 3.0).x) * smoothstep(0.55, 0.85, W.Noise(v / float2(75.0, 17.0)).x * 0.65 + W.Noise(v / float2(24.0, 8.0) + 2.0).x * 0.4) * Calm * 0.55 * saturate(Run.w * 1.6 - 0.6);
float Fine = lerp(0.6, W.Noise(f / 5.0).x * 0.7 + W.Noise(f / 2.3 + 9.0).x * 0.5, Near);
Foam = saturate((smoothstep(0.42, 0.66, Break) * max(Edge, Round) + Streak) * (0.35 + Fine)) * FoamAmount;
// The bed is as flat as the floor it lies on: the water is thickened towards the middle so that it reads as deep.
float Deep = smoothstep(0.0, 1.0, saturate(Shore / 430.0));
Thick = (0.12 + Deep * Deep * Depth) / 7.0;
// Silt turning over in it, and ripples a little lighter on the side towards the flow: something to see from straight above.
Silt = 0.55 + 0.6 * W.Noise(v / float2(330.0, 150.0) + 21.0).x + 0.5 * W.Noise(v / float2(95.0, 52.0) + 8.0).x;
Silt = clamp(Silt + (g.x + 0.5 * g.y) * 1.6, 0.3, 2.2);
// Light the ripples gather on the bed, in the shallows.
float2 c = p + gw * 320.0 + (float2(W.Noise(p / 55.0 + T * 0.2).x, W.Noise(p / 55.0 + 13.0 - T * 0.2).x) - 0.5) * 60.0;
float Net = min(1.0 - abs(2.0 * W.Noise(c / 41.0 + T * 0.3).x - 1.0), 1.0 - abs(2.0 * W.Noise(c / 29.0 - T * 0.25 + 5.0).x - 1.0));
Bed = 0.62 + 0.75 * Net * Net * Net * (1.0 - Deep) * Near;
Rough = lerp(lerp(0.13, 0.05, Mid), 0.75, Foam);
// Its own paint: only the foam's is seen, but the comic look asks every surface for it, to tell its light from its colour.
Paint = lerp(float3(0.11, 0.058, 0.024), float3(0.045, 0.052, 0.020), Deep);
Paint = lerp(Paint, float3(0.62, 0.64, 0.6), smoothstep(0.1, 0.5, Foam / max(FoamAmount, 0.001)));
return Foam;
'''

try:
    import unreal
except ImportError:
    unreal = None       # (read outside the engine, only for the maths)


def make():
    PKG, NAME = '/Game/PW/Zones', 'M_PW_Water'
    mel, eal = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
    wrong = []

    path = PKG + '/' + NAME
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PKG, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property('tangent_space_normal', False)

    def add(kind, x, y):
        return mel.create_material_expression(mat, kind, x, y)

    def join(a, out, b, *names):
        """Joins two nodes; a pin may be called one of several names."""
        if not any(mel.connect_material_expressions(a, out, b, n) for n in names):
            wrong.append('%s -> %s' % (out or a.get_class().get_name(), names[0]))

    def end(a, out, prop, name):
        if not mel.connect_material_property(a, out, prop):
            wrong.append('%s -> %s' % (out, name))

    def number(name, value, y):
        n = add(unreal.MaterialExpressionScalarParameter, -1300, y)
        n.set_editor_property('parameter_name', name)
        n.set_editor_property('default_value', value)
        return n

    def four(name, value, y):
        """All four numbers of a vector parameter (its first pin gives three)."""
        n = add(unreal.MaterialExpressionVectorParameter, -1500, y)
        n.set_editor_property('parameter_name', name)
        n.set_editor_property('default_value', unreal.LinearColor(*value))
        both = add(unreal.MaterialExpressionAppendVector, -1300, y)
        join(n, '', both, 'A')
        join(n, 'A', both, 'B')
        return both

    inputs = {
        'WP': add(unreal.MaterialExpressionWorldPosition, -1300, -500),
        'Cam': add(unreal.MaterialExpressionCameraPositionWS, -1300, -400),
        'PD': add(unreal.MaterialExpressionPixelDepth, -1300, -300),
        'SD': add(unreal.MaterialExpressionSceneDepthWithoutWater, -1300, -200),
        'T': add(unreal.MaterialExpressionTime, -1300, -100),
        'CutA': four('CutA', (0.0, 0.0, 0.0, 500.0), 0),
        'CutB': four('CutB', (1000.0, 0.0, 0.0, 500.0), 150),
        'Run': four('Run', (0.0, 1000.0, 60.0, 1.0), 300),
        'FoamAmount': number('FoamAmount', 0.07, 450),
        'Depth': number('Depth', 70.0, 550),
    }
    node = add(unreal.MaterialExpressionCustom, -800, 0)
    node.set_editor_property('description', 'PWWater')
    node.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    node.set_editor_property('inputs', pins)
    outs = []
    one, three = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
    for name, sort in (('Normal', three), ('Mask', one), ('Foam', one), ('Thick', one), ('Bed', one), ('Rough', one), ('Silt', one), ('Paint', three)):
        out = unreal.CustomOutput()
        out.set_editor_property('output_name', name)
        out.set_editor_property('output_type', sort)
        outs.append(out)
    node.set_editor_property('additional_outputs', outs)
    node.set_editor_property('code', ('struct FPWWater\n{' + SHARED + '};\nFPWWater W;' + MAIN).strip())
    for name, source in inputs.items():
        join(source, '', node, name)

    # What the water drinks out of the light, and what it throws back: its colour, for every centimetre of depth.
    body = add(unreal.MaterialExpressionSingleLayerWaterMaterialOutput, -100, 500)
    for name, value, y, pin in (('Absorb', (0.0066, 0.0062, 0.0110, 1.0), 700, 'AbsorptionCoefficients'), ('Scatter', (0.00018, 0.00018, 0.00008, 1.0), 850, 'ScatteringCoefficients')):
        tint = add(unreal.MaterialExpressionVectorParameter, -500, y)
        tint.set_editor_property('parameter_name', name)
        tint.set_editor_property('default_value', unreal.LinearColor(*value))
        times = add(unreal.MaterialExpressionMultiply, -300, y)
        join(tint, '', times, 'A')
        join(node, 'Thick', times, 'B')
        if name == 'Scatter':
            stirred = add(unreal.MaterialExpressionMultiply, -200, y + 100)
            join(times, '', stirred, 'A')
            join(node, 'Silt', stirred, 'B')
            times = stirred
        join(times, '', body, pin, pin.replace('Coefficients', ' Coefficients'))
    join(node, 'Bed', body, 'ColorScaleBehindWater', 'Color Scale Behind Water')

    shine = add(unreal.MaterialExpressionConstant, -300, -100)
    shine.set_editor_property('r', 0.255)
    P = unreal.MaterialProperty
    end(node, 'Paint', P.MP_BASE_COLOR, 'base colour')
    end(shine, '', P.MP_SPECULAR, 'specular')
    end(node, 'Rough', P.MP_ROUGHNESS, 'roughness')
    end(node, 'Normal', P.MP_NORMAL, 'normal')
    end(node, 'Mask', P.MP_OPACITY_MASK, 'mask')
    # (On this kind of water, opacity is how much of the solid colour, here the foam, covers it.)
    end(node, 'Foam', P.MP_OPACITY, 'opacity')
    mel.recompile_material(mat)
    saved = eal.save_asset(path, only_if_is_dirty=False)
    unreal.log_warning('PWWATER saved %s, %s' % (saved, 'NOT JOINED: ' + '; '.join(wrong) if wrong or not saved else 'all there'))


if unreal:
    make()
