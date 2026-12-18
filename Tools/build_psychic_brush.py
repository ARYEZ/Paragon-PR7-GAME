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

SHELL = r"""
// World normal coordinates keep the fracture cells continuous across UV seams.
float3 n = normalize(NormalWS + float3(.00001,0,0));
float t = Seconds;
float rim = pow(saturate(1.-abs(dot(n,ViewWS))),1.8);
float3 p = n * 4.7;
p += .22*sin(p.yzx*1.6+t) + .063*cos(p.zxy*4.-t*3.);
float3 baseCell = floor(p);
float2 nearest = float2(20.,20.);
[unroll] for(int iz=-1;iz<=1;iz++)
[unroll] for(int iy=-1;iy<=1;iy++)
[unroll] for(int ix=-1;ix<=1;ix++)
{
    float3 cell = baseCell+float3(ix,iy,iz);
    float3 rnd = frac(cell * float3(.1031,.11369,.13787));
    rnd += dot(rnd, rnd.yzx+19.19);
    float3 delta = cell+.16+.68*frac((rnd.xxy+rnd.yzz)*rnd.zyx)-p;
    float dist2 = dot(delta,delta);
    nearest = float2(min(nearest.x,dist2),min(nearest.y,max(nearest.x,dist2)));
}
float gap = nearest.y-nearest.x;
float fault = 1.-smoothstep(.009,.056,gap);
float ink = 1.-smoothstep(.04,.115,gap);
float roll = .5+.5*sin(p.z*2.-t*5.+sin(p.y*2.+t));
float wisp = .5+.5*sin(4.*p.z + t*3.+3.*sin(p.x*1.7+sin(p.y+t)));
float3 rgb = Tint.rgb;
float coverage = 0.;
if(Motif < .5 || Motif > 4.5)
{
    // Barrier or travelling pressure front. A strike relights the seams.
    float fire = fault*(.15+.64*pow(roll,6.)+Surge);
    rgb *= .04+rim*1.5+fire*2.;
    rgb += float3(1.,.85,1.)*fire*fire;
    coverage = .04+.49*rim+ink*(.14+.4*Surge);
    if(Motif > 4.5)
    {
        float dust = (1.-smoothstep(0.,.48,abs(n.z)))*(.38+.55*wisp)*(.62+.38*roll);
        rgb += float3(1.,.53,.23)*dust;
        coverage += dust*.63;
    }
}
else if(Motif < 1.5)
{
    // Distortion around the wearer or lifted enemy.
    rgb *= (.04+.7*rim)*wisp + .45*pow(roll,12.)*fault;
    coverage = .025+rim*.26+.086*wisp;
}
else if(Motif < 2.5)
{
    // A low bank of mist, feathered at the rim.
    float fog = (1.-rim)*(.15+roll*.34+wisp*.2);
    rgb *= .35*fog;
    coverage = .45*fog;
}
else if(Motif < 3.5)
{
    // Split portal with a hot amber vein through the violet edge.
    float band = smoothstep(.19,.95,rim);
    rgb = lerp(float3(.94,.025,.66),float3(1.,.32,.018),smoothstep(-.2,.2,n.x));
    rgb *= .022+band*2.7+fault*(.2+1.8*roll);
    rgb += pow(band,5.)*1.9;
    coverage = .82+ink*.15;
}
else
{
    // Torn silhouette, used on a copy of the animated pose.
    float flakes = smoothstep(.09,.42,roll+.24*wisp);
    rgb *= flakes*(.1+1.6*rim+fault*.55);
    coverage = flakes*(.14+.6*rim);
}
return float4(rgb*saturate(Opacity)/max(Exposure,.0001),saturate(coverage*Opacity));
"""

def build(name, shell=False, refract=False, scar=False):
    folder = '/Game/PW/Psychic'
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
    mat.set_editor_property('two_sided', not shell)
    if shell:
        mat.set_editor_property('used_with_skeletal_mesh', True)
    edit = ue.MaterialEditingLibrary
    def expression(kind, x, y):
        return edit.create_material_expression(mat, kind, x, y)
    inputs = {
        'UV': expression(ue.MaterialExpressionTextureCoordinate, -950, -440),
        'Exposure': expression(ue.MaterialExpressionEyeAdaptation, -950, -265),
        'Tint': expression(ue.MaterialExpressionVectorParameter, -950, -80)
    }
    if shell:
        del inputs['UV']
        inputs['NormalWS'] = expression(ue.MaterialExpressionPixelNormalWS, -960, -640)
        inputs['ViewWS'] = expression(ue.MaterialExpressionCameraVectorWS, -960, -820)
        inputs['Surge'] = expression(ue.MaterialExpressionScalarParameter, -960, -990)
        inputs['Surge'].set_editor_property('parameter_name', 'Surge')
    inputs['Tint'].set_editor_property('parameter_name', 'Tint')
    inputs['Tint'].set_editor_property('default_value', ue.LinearColor(.7, .04, 1., 1.))
    for key, initial in [('Opacity', 1.), ('Seconds', 0.), ('Motif', 0.)]:
        scalar = expression(ue.MaterialExpressionScalarParameter, -950, 160*len(inputs)-320)
        scalar.set_editor_property('parameter_name', key)
        scalar.set_editor_property('default_value', initial)
        inputs[key] = scalar
    node = expression(ue.MaterialExpressionCustom, -530, 0)
    node.set_editor_property('code', (SCAR if scar else SHELL if shell else BRUSH).strip())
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
    if refract:
        # Some render paths only support the emissive shimmer.
        try:
            mat.set_editor_property('refraction_method', ue.RefractionMode.RM_INDEX_OF_REFRACTION)
            index = expression(ue.MaterialExpressionScalarParameter, -185, 385)
            index.set_editor_property('parameter_name', 'Bend')
            index.set_editor_property('default_value', 1.)
            if not edit.connect_material_property(index, '', ue.MaterialProperty.MP_REFRACTION):
                ue.log_warning('Refraction pin disabled. Using shimmer only.')
        except Exception as exc:
            ue.log_warning('Using shimmer only: ' + str(exc))
    edit.recompile_material(mat)
    if not ue.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError('Cannot save ' + path)

build('M_PW_Brush01')
build('M_PW_PsiShell03', True)
build('M_PW_PsiLens03', True, True)

SCAR = r"""
float2 p = UV*2.-1.;
float r = length(p);
float angle = atan2(p.y,p.x+.00001);
float edge = r+.024*sin(angle*9.)+.013*sin(angle*21.)+.012*cos(angle*39.);
float rim = 1.-smoothstep(.012,.049,abs(edge-.536));
float cuts = 0.;
[unroll] for(int j=0;j<11;j++)
{
    float a = j*2.39996;
    float2 axis = float2(cos(a),sin(a));
    float u = dot(p,axis);
    float v = dot(p,float2(-axis.y,axis.x));
    v += .029*sin(23.*u+a)+.014*sin(59.*u+a*3.);
    float endAt = .74+.18*sin(7.*a);
    float w = .017*saturate(1.-u/endAt);
    float d = min(abs(v),abs(v+.57*max(0.,u-.44))+.004);
    cuts = max(cuts,(1.-smoothstep(w,w+.006,d))*smoothstep(.09,.31,u)*(1.-smoothstep(endAt-.05,endAt,u)));
}
float pit = 1.-smoothstep(.22,.55,edge);
float soot = (1.-smoothstep(.44,.87,edge))*(.33+.13*sin(p.x*147.)*sin(p.y*99.));
float alpha = saturate(pit*.65+rim*.35+cuts+soot)*Opacity;
float heat = exp(-Seconds*3.4)*(cuts*1.8+rim*.53+pit*.23);
float3 col = Tint.rgb*heat*Opacity + float3(.036,.024,.034)*alpha;
return float4(col / max(.0001,Exposure),alpha);
"""
build('M_PW_Scar04', scar=True)

# Original mono one-shots. Each contains its own late reflections so one
# impact consumes one voice. No runtime synthesizer or continuous loops.
def pressure_pcm(kind):
    from math import sin, exp, pi, tanh
    import random
    from array import array
    rng = random.Random(418 + kind)
    rate = 32000
    base, fall, life, snap, ring = [
        (79, 145, .125, .83, 885), (50, 205, .25, .9, 550),
        (43, 102, .34, .59, 281), (38, 80, .55, .46, 167),
        (91, 43, .26, .36, 1230), (132, -51, .37, .08, 396),
        (60, -35, .34, .14, 231), (63, 82, .285, .45, 713)
    ][kind]
    output = array('h')
    dry = []
    air = bass = 0.
    for i in range(int(rate*(life*3.4+.31))):
        t = i/rate
        n = rng.uniform(-1,1)
        air += .31*(n-air)
        bass += .041*(air-bass)
        phase = 2*pi*(base*t + fall*.039*(1-exp(-t/.039)))
        attack = min(1,t/(.064 if kind in (5,6) else .002))
        low = .62*sin(phase)*exp(-t/life)
        body = (.28*sin(phase*2.04)+.16*sin(phase*3.06)+.09*sin(phase*4.09)+1.35*bass)*exp(-t/(life*.62))
        crack = snap*((n-air)*.46*exp(-t/.024)+air*.51*exp(-t/.115))
        glass = .117*sin(2*pi*ring*t + 3.9*sin(43*t))*exp(-t/(.19+life*.35))
        if kind in (2,3):
            for delay in ([.135] if kind==2 else [.18,.42,.61]):
                if t>delay:
                    u = t-delay
                    body += min(1,u*180)*(.34*sin(u*315)+bass*1.6)*exp(-u/.13)
        if kind == 5:
            glass += .14*sin(2*pi*594*t)*exp(-t/.32)
        if kind == 6:
            air_pull = .5-.5*sin(9*t)
            body += air*air_pull*.49*exp(-t/.28)
        dry.append(attack*(low+body+crack+glass))
        value = dry[i]
        for delay, gain in ((.053,.16),(.087,-.108),(.152,.086),(.241,.046)):
            j = i-int(rate*delay)
            if j >= 0:
                value += gain*dry[j]
        output.append(round(26300*tanh(value)*min(1.,max(0.,(life*3.4+.31-t)*35))))
    return rate, output

def make_pressure():
    import os
    import wave
    folder = '/Game/PW/Psychic'
    raw = os.path.abspath(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))
    raw = os.path.join(raw, 'PsiWeight04')
    os.makedirs(raw, exist_ok=True)
    for k in range(8):
        name = 'S_PW_Weight04_' + str(k)
        if ue.EditorAssetLibrary.does_asset_exist(folder+'/'+name):
            continue
        rate, pcm = pressure_pcm(k)
        filename = os.path.join(raw,name+'.wav')
        with wave.open(filename,'wb') as wav:
            wav.setparams((1,2,rate,0,'NONE','not compressed'))
            wav.writeframes(pcm.tobytes())
        task = ue.AssetImportTask()
        for key, value in [('filename', filename), ('destination_path', folder),
                           ('automated', True), ('save', True), ('replace_existing', False)]:
            task.set_editor_property(key,value)
        ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        if not ue.EditorAssetLibrary.does_asset_exist(folder+'/'+name):
            raise RuntimeError('Audio import failed for '+name)

make_pressure()
