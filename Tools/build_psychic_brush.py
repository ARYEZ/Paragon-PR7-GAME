"""Create the optional, local unlit brush material for psychic powers."""
import unreal as ue

BRUSH = r"""
// Plane coordinates. Distances are negative inside an ink stroke.
float2 p = 2.0 * UV - 1.0;
float r = max(0.0001, length(p));
float a = atan2(p.y, p.x + 0.00001);
float t = Seconds;
float d = 2.0;
float glint = 0.0;
float width = 0.024;
float tear = sin(11.*a + 3.*t)*.015 + sin(29.*a - 5.*t)*.008;
float outline = .034;
float shade = .6+.4*sin(3.*a+6.*t);
if (Motif < .5)
{
    // Needle of light with an asymmetric crown of torn paper spikes.
    float b = a + .32*t;
    float points = pow(abs(cos(7.*b + .45*sin(5.*b))), 12.);
    float spear = pow(abs(cos(2.*b+.34)), 32.);
    float shape = .235 + .48*max(spear,points*(.67+.33*cos(3.*b))) + tear;
    d = r-shape;
    float rays = r - (.25 + .62*pow(abs(cos(13.*b)),60.));
    d = min(d, max(rays,.48-r));
    glint = saturate(1.-r*4.) + .6*exp(-abs(p.y)*57.-abs(p.x)*4.);
    width = .086;
}
else if (Motif < 1.5)
{
    // Narrow current with two broken carriers winding around it.
    float x = saturate(UV.x);
    float env = pow(max(.0001,sin(x*3.14159)),.6);
    float q = 27.*x - 19.*t;
    float wiggle = (.057*sin(q) + .026*sin(3.*q+1.4) + .012*sin(8.*q))*env;
    float y = p.y - wiggle;
    d = abs(y)-(.068+.13*env);
    float braid = abs(y-.48*env*sin(q*.66))-.043*env;
    float slash = abs(y+.57*env*sin(q*.55+.8))-.029*env;
    d = min(d,min(braid,slash));
    glint = exp(-abs(y)*13.) + exp(-abs(y)*5.)*pow(saturate(cos(q*.58)),10.);
    shade = .55+.45*sin(q*.7);
    width = .095;
    outline = .056;
}
else if (Motif < 2.5)
{
    // An uneven wavefront. The inner stroke breaks into separate crescents.
    float b = a*3.-t*6.;
    float rim = .79 + tear;
    d = abs(r-rim)-.032-.025*shade;
    d = min(d,abs(r-rim+.135)-.034*sin(b));
    float teeth = max(abs(r-.58)-.165,abs(sin(29.*a+.35*sin(7.*a)))*.21-.008);
    d = min(d,teeth+.075*max(0.,cos(9.*a)));
    outline = .016;
    width = .035;
}
else if (Motif < 3.5)
{
    // Orbiting brush crescents and broken diamonds.
    float b = 4.*a-3.*t;
    d = abs(r-.64)-.069*cos(b);
    d = min(d,abs(r-.76)-.025*sin(b-1.4));
    float gem = abs(r-.46)+.19*abs(sin(2.*a-1.5*t));
    d = min(d,gem-.082);
    width = .052;
}
else if (Motif < 4.5)
{
    // Psychic iris, tapered eyelids and split pupil.
    float lid = abs(p.y)*1.48 + p.x*p.x*1.15;
    d = max(abs(lid-.69)-.055,abs(p.x)-.78);
    d = min(d, abs(r-.34)-.044);
    d = min(d, abs(p.x)+abs(p.y)*.38-.105-.017*sin(t*4.));
    d = min(d,abs(r-.64)-.03*cos(5.*a-t*3.));
    glint = exp(-length(p-float2(-.09,-.12))*17.);
    width = .052;
}
else if (Motif < 5.5)
{
    // Spiral blades rotate around a dark opening.
    float v = sin(4.*a-10.*r+5.*t)+tear*5.;
    float spiral = abs(v)*.155 - .12*(.94-r);
    d = max(spiral,max(.15-r,r-.86));
    d = min(d,abs(r-.17)-.025);
    width = .072;
    outline = .022;
}
else if (Motif < 6.5)
{
    // Spectral fire around the body's edges. Leave the middle open.
    float h = saturate(.5-.5*p.y);
    float w = .56+.24*sin(3.14*h);
    float wave = sin(12.*p.x+8.*h-7.*t)+.45*sin(27.*p.x-12.*h+11.*t);
    float flame = abs(abs(p.x)-w+.085*wave)-.12*(1.-h);
    d = max(flame,h-.69-.18*wave);
    d = min(d, max(abs(abs(p.x)-w+.19+.04*wave)-.024,h-.37-.09*wave));
    width = .06;
}
else if (Motif < 7.5)
{
    // Reverse-flow siphon. Three distinct packets follow the curved strand.
    float x = UV.x;
    float env = sin(x*3.14159);
    float carrier = p.y-.43*sin(x*11.-t*7.)*env;
    float packet = pow(saturate(cos(18.85*x-18.*t)),10.);
    d = abs(carrier)-(.046+.125*packet);
    d = min(d, abs(p.y+.44*cos(9.*x-8.*t)*env)-.028);
    glint = packet*exp(-abs(carrier)*9.);
    width = .068;
}
else
{
    // A split lozenge for allied constructs.
    float k = abs(p.x)*1.4+abs(p.y);
    d = abs(k-.67)-.051;
    d = min(d,k-.265-.037*sin(5.*t));
    d = min(d,abs(r-.75)-.036*cos(4.*a-4.*t));
    width = .094;
}
float aa = .009;
float body = 1.-smoothstep(-aa,aa,d);
float ink = 1.-smoothstep(outline-aa,outline+aa,d);
float hot = smoothstep(.29,.82,-d/width);
float halo = exp(-max(0.,d)*10.);
float2 uvEdge = saturate((1.-abs(p))*12.);
float visibility = saturate(Opacity)*uvEdge.x*uvEdge.y;
float3 border = float3(.012,.004,.029);
float3 color = lerp(Tint.rgb*float3(.58,.36,.78),Tint.rgb*2.15,shade);
color = lerp(color,float3(3.6,2.7,4.2),hot*.89);
float3 rgb = lerp(border*ink,color,body) + glint*float3(2.1,1.7,2.5);
rgb += Tint.rgb*halo*(1.-ink)*.31;
return float4(rgb * visibility / max(Exposure,.0001), visibility * saturate(ink*.96+halo*.11));
"""

def build():
    folder = '/Game/PW/Psychic'
    name = 'M_PW_Brush01'
    path = folder + '/' + name
    if ue.EditorAssetLibrary.does_asset_exist(path):
        if not isinstance(ue.EditorAssetLibrary.load_asset(path), ue.Material):
            raise RuntimeError('Unexpected asset at ' + path)
        return
    mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    if not mat:
        raise RuntimeError('Cannot create ' + path)
    mat.set_editor_property('shading_model', ue.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('blend_mode', ue.BlendMode.BLEND_ALPHA_COMPOSITE)
    mat.set_editor_property('two_sided', True)
    edit = ue.MaterialEditingLibrary
    def expression(kind, x, y):
        return edit.create_material_expression(mat, kind, x, y)
    inputs = {
        'UV': expression(ue.MaterialExpressionTextureCoordinate, -950, -440),
        'Exposure': expression(ue.MaterialExpressionEyeAdaptation, -950, -265),
        'Tint': expression(ue.MaterialExpressionVectorParameter, -950, -80)
    }
    inputs['Tint'].set_editor_property('parameter_name', 'Tint')
    inputs['Tint'].set_editor_property('default_value', ue.LinearColor(.7, .04, 1., 1.))
    for key, initial in [('Opacity', 1.), ('Seconds', 0.), ('Motif', 0.)]:
        scalar = expression(ue.MaterialExpressionScalarParameter, -950, 160*len(inputs)-320)
        scalar.set_editor_property('parameter_name', key)
        scalar.set_editor_property('default_value', initial)
        inputs[key] = scalar
    node = expression(ue.MaterialExpressionCustom, -530, 0)
    node.set_editor_property('code', BRUSH.strip())
    node.set_editor_property('output_type', ue.CustomMaterialOutputType.CMOT_FLOAT4)
    pins = []
    for key in inputs:
        pin = ue.CustomInput()
        pin.set_editor_property('input_name', key)
        pins.append(pin)
    node.set_editor_property('inputs', pins)
    for key, src in inputs.items():
        if not edit.connect_material_expressions(src, '', node, key):
            raise RuntimeError('Missing brush input ' + key)
    for idx, prop in enumerate([ue.MaterialProperty.MP_EMISSIVE_COLOR, ue.MaterialProperty.MP_OPACITY]):
        mask = expression(ue.MaterialExpressionComponentMask, -185, idx*155)
        for channel in 'rgba':
            mask.set_editor_property(channel, (channel == 'a') == (idx == 1))
        if not edit.connect_material_expressions(node, '', mask, '') or not edit.connect_material_property(mask, '', prop):
            raise RuntimeError('Failed to wire the brush output')
    edit.recompile_material(mat)
    if not ue.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError('Cannot save ' + path)

build()
