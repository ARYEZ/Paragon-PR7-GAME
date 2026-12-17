"""Build two original post-process materials in the editor. No third-party textures."""
from pathlib import Path
import unreal as ue

# HDR scene, ahead of depth of field. Use a separate, visible-surface mask for the cast.
FIGURE = r"""
float2 st = GetDefaultSceneTextureUV(Parameters, PPI_SceneDepth);
float2 px = GetSceneTextureBufferSize(PPI_SceneDepth).zw;
float res = clamp(GetSceneTextureViewSize(PPI_SceneDepth).y / 1080.0, 0.64, 2.5);
float z = max(1.0, SurfaceDepth.r);
float3 src = max(Image.rgb, 0.0);
float figure = (1.0 - smoothstep(0.5, 1.85, abs(Matte.r - z))) * (1.0 - smoothstep(6500., 12500., z));
float modelID = floor(SurfaceType.r + 0.5);
float skin = (modelID == 3 || modelID == 5 || modelID == 9) ? 1.0 : 0.0;
float leaf = (modelID == 6 || modelID == 2) ? 1.0 : 0.0;
float3 n = WorldN.rgb;
float3 v = mul(n, (float3x3)ResolvedView.TranslatedWorldToView);
float3 L = float3(.2126,.7152,.0722);
float y = max(.0001, dot(src,L));
float scale = max(.0001, View.PreExposure);
float3 dye = max(Pigment.rgb,0.0);
float albedo = dot(dye,L);
float proximity = 1.0 - smoothstep(850., 8200., z);

// A high side key breaks broad surfaces into shadow, reflected light and silver highlight planes.
float plane = dot(v, float3(-.61,.68,-.405));
float width = BrushWeight * res * lerp(.82,2.35,figure) * lerp(.78,1.21,saturate(.5-plane));
float boundary = 0.0;
float fold = 0.0;
float3 nSum = n * 2.0;
float sampleCount = 2.0;
float nearDepth = z;
float2 dirs[4] = {float2(1,0),float2(-1,0),float2(0,1),float2(0,-1)};
[unroll] for (int i=0; i<4; ++i)
{
    float2 p = ClampSceneTextureUV(st + dirs[i]*px*max(.85,width),PPI_SceneDepth);
    float d = SceneTextureLookup(Parameters,p,PPI_SceneDepth,false).r;
    float3 q = SceneTextureLookup(Parameters,p,PPI_WorldNormal,false).rgb;
    float gap = abs(d-z) / max(12.,min(z,d));
    float contiguous = 1.0 - smoothstep(.009,.038,gap);
    nearDepth = min(nearDepth,d);
    // Wide line on the dark side, finer on the side facing the key.
    float taper = saturate(.59 + .32*dot(dirs[i],float2(.65,.75)) - .27*plane);
    boundary = max(boundary,smoothstep(.021,.080,gap)*taper);
    fold = max(fold,contiguous*(1.0-saturate(dot(q,n))));
    nSum += q * contiguous;
    sampleCount += contiguous;
}
float3 flatN = nSum / sampleCount;
float3 brushN = mul(flatN,(float3x3)ResolvedView.TranslatedWorldToView);
float brush = dot(brushN,float3(-.61,.68,-.405));
float lit = log2(max(.001,y / (scale * (.055 + albedo))));
float key = .67*brush + .33*clamp(lit*.42,-1.,1.);
float shadow = 1.-smoothstep(-.135,-.058,key);
float planeLight = smoothstep(.205,.29,key);
float shine = smoothstep(.55,.66,key);
float3 under = float3(.34,.335,.52);
float3 mid = float3(.86,.82,.93);
float3 top = float3(1.16,1.095,1.03);
float3 ramp = lerp(lerp(mid,under,shadow),top,planeLight);
float3 leather = lerp(src, dye*(y/max(.055,albedo)), .28*figure);
float3 paint = leather*ramp;
float face = skin*figure;
paint = lerp(paint,src*float3(1.07,.915,.93),face*.41);
float grazing = 1.-saturate(abs(brushN.z));
float silver = smoothstep(.57,.76,grazing)*smoothstep(-.19,.27,brush);
float metal = (1.-skin)*figure*(1.-smoothstep(.06,.35,albedo));
paint += float3(.79,.76,1.) * (silver*.48 + shine*.14) * (y+.075*scale) * (.42*figure+metal);
float3 muted = lerp(dot(paint,L).xxx,paint,.74);
float3 result = lerp(lerp(src,muted,.63),paint,figure);
float crease = smoothstep(.30,.74,fold)*proximity*(1.-.9*skin);
float stroke = max(boundary*(.41+.8*figure), crease*(.19+.48*figure));
stroke *= (1.-.82*leaf)*(1.-smoothstep(2800.,11000.,nearDepth));
float3 carbon = float3(.009,.007,.019)*min(scale,y*4.);
float preserve = max(modelID==0 ? 1. : 0.,smoothstep(3.1,5.8,lit));
result = lerp(result,src,preserve);
return lerp(result,carbon,saturate(stroke)*(1.-.76*preserve));
"""

# Final-resolution press layer. Spatial masks leave highlights, deep shadows and flat skies clean.
PRESS = r"""
float2 st = GetDefaultSceneTextureUV(Parameters,PPI_PostProcessInput0);
float4 size = GetSceneTextureBufferSize(PPI_PostProcessInput0);
float2 p = st * size.xy;
float screen = clamp(GetSceneTextureViewSize(PPI_PostProcessInput0).y / 1080.,.8,3.);
float3 c = max(Image.rgb,0.);
float3 luma = float3(.2126,.7152,.0722);
float y = dot(c,luma);
float high = max(max(c.r,c.g),c.b);
float low = min(min(c.r,c.g),c.b);
float saturation = (high-low)/max(high,.05);
float warmth = smoothstep(.055,.32,c.r-c.b);
float plasma = smoothstep(.04,.24,c.b-c.g);
float live = smoothstep(.48,.9,high)*smoothstep(.21,.57,saturation)*max(warmth,plasma);
float2 delta = size.zw*screen*1.7;
float edge = 0.;
float lightNear = 0.;
float2 offsets[4] = {float2(1,0),float2(-1,0),float2(0,1),float2(0,-1)};
[unroll] for (int j=0;j<4;++j)
{
    float2 at = ClampSceneTextureUV(st+offsets[j]*delta,PPI_PostProcessInput0);
    float3 linkColor = SceneTextureLookup(Parameters,at,PPI_PostProcessInput0,false).rgb;
    edge = max(edge, abs(y-dot(linkColor,luma)));
    float hue = max(linkColor.r-linkColor.b,linkColor.b-linkColor.g);
    lightNear = max(lightNear,smoothstep(.12,.46,hue)*smoothstep(.59,.94,max(linkColor.r,linkColor.b)));
}
// Cool graphite shadows, restrained dusty mauve midtones, warm ivory in the light.
float shadow = 1.-smoothstep(.055,.39,y);
float3 paper = lerp(c, float3(y,y,y),.16*(1.-live));
paper = (paper-.36)*1.085+.36;
paper = max(paper,float3(.014,.011,.026));
paper += float3(.012,.006,.036) * shadow;
paper *= lerp(float3(1.,.99,1.015),float3(1.04,1.,.956),smoothstep(.46,.9,y));
float2 xy = p/screen;
float2 cell = float2(dot(xy,float2(.866,.5)),dot(xy,float2(-.5,.866))) / 5.75;
float radius = lerp(.40,.09,smoothstep(.08,.55,y));
float dotMask = 1.-smoothstep(radius-.088,radius+.088,length(frac(cell)-.5));
// Long curved slashes with gaps in the first plate, a finer crossing plate in deep folds.
float u = dot(xy,float2(.76,.65))+.93*sin(xy.x*.041+xy.y*.018);
float w = dot(xy,float2(-.53,.85))+.68*sin(xy.y*.067);
float cut = 1.-smoothstep(.025,.145,abs(frac(u/7.8)-.5));
cut *= smoothstep(-.5,.75,sin(w*.117+floor(u/7.8)*2.37));
float crossCut = (1.-smoothstep(.015,.114,abs(frac(w/6.4)-.5)))*shadow;
float tooth = smoothstep(.014,.095,edge);
float plate = lerp(.4*dotMask,cut+.53*crossCut,smoothstep(.08,.25,shadow));
float gate = smoothstep(.04,.135,y)*(1.-smoothstep(.37,.62,y))*(1.-live);
paper *= 1.-saturate(plate*PrintAmount*gate*(.24+.76*tooth));
// Keep the hues that distinguish powers. Give saturated arcs a dark keyline and a narrow hot centre.
float darkSide = lightNear*smoothstep(.12,.36,edge)*(1.-smoothstep(.11,.46,y));
paper *= 1.-.57*darkSide;
float3 radiant = max(0.,lerp(y.xxx,c,1.23));
radiant += .12*smoothstep(.85,1.,high)*smoothstep(.22,.52,y)*float3(1.,.83,.89);
return lerp(paper,radiant,live);
"""

PACKAGE = '/Game/PW/GraphicNovel'
edit = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary


def create_pass(name, stage, source, samplers, control, value):
    path = PACKAGE + '/' + name
    # Versioned names keep a repeated launch from overwriting edited materials.
    if assets.does_asset_exist(path):
        if not isinstance(assets.load_asset(path), ue.Material):
            raise RuntimeError('Unexpected asset at ' + path)
        return
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(
        name, PACKAGE, ue.Material, ue.MaterialFactoryNew())
    if not material:
        raise RuntimeError('Cannot create ' + path)
    material.set_editor_property('material_domain', ue.MaterialDomain.MD_POST_PROCESS)
    material.set_editor_property('blendable_location', stage)
    shader = edit.create_material_expression(material, ue.MaterialExpressionCustom, -360, 0)
    shader.set_editor_property('code', source.strip())
    shader.set_editor_property('output_type', ue.CustomMaterialOutputType.CMOT_FLOAT3)
    shader.set_editor_property('description', name)
    wires = {}
    for index, (label, channel) in enumerate(samplers.items()):
        sample = edit.create_material_expression(material, ue.MaterialExpressionSceneTexture, -850, index*195)
        sample.set_editor_property('scene_texture_id', channel)
        wires[label] = sample
    parameter = edit.create_material_expression(material, ue.MaterialExpressionScalarParameter, -850, len(wires)*195)
    parameter.set_editor_property('parameter_name', control)
    parameter.set_editor_property('default_value', value)
    wires[control] = parameter
    pins = []
    for label in wires:
        pin = ue.CustomInput()
        pin.set_editor_property('input_name', label)
        pins.append(pin)
    shader.set_editor_property('inputs', pins)
    for label, node in wires.items():
        if not edit.connect_material_expressions(node, '', shader, label):
            raise RuntimeError('Disconnected input ' + label)
    if not edit.connect_material_property(shader, '', ue.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError('Cannot wire ' + path)
    edit.recompile_material(material)
    if not assets.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError('Cannot save ' + path)


def main():
    channel = ue.SceneTextureId
    stage = ue.BlendableLocation
    create_pass('M_PW_Figure01', stage.BL_SCENE_COLOR_BEFORE_DOF, FIGURE, {
        'Image': channel.PPI_POST_PROCESS_INPUT0,
        'WorldN': channel.PPI_WORLD_NORMAL,
        'SurfaceDepth': channel.PPI_SCENE_DEPTH,
        'Matte': channel.PPI_CUSTOM_DEPTH,
        'SurfaceType': channel.PPI_SHADING_MODEL_ID,
        'Pigment': channel.PPI_BASE_COLOR,
    }, 'BrushWeight', 1.0)
    create_pass('M_PW_Press01', stage.BL_SCENE_COLOR_AFTER_TONEMAPPING, PRESS,
                {'Image': channel.PPI_POST_PROCESS_INPUT0}, 'PrintAmount', 0.42)
    ue.log('PW_GRAPHIC_NOVEL_READY')


main()
