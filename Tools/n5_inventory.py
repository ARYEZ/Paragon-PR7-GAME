# Inventory of the N5 character packs (and our older character packs) for the First Nation faction.
# Run with Unreal closed:
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script="<full path>/Tools/n5_inventory.py" -unattended -nosplash
# Writes Saved/FirstNation/inventory_raw.json. Nothing in the packs is changed or saved.
import json
import os
import unreal

ROOTS = ["/Game/QuangPhan", "/Game/Linhi", "/Game/ArianaCharacter", "/Game/PP801Character_P1"]
OUT = os.path.join(unreal.Paths.project_saved_dir(), "FirstNation")
os.makedirs(OUT, exist_ok=True)

reg = unreal.AssetRegistryHelpers.get_asset_registry()
mel = unreal.MaterialEditingLibrary


def safe(fn, default=None):
    try:
        return fn()
    except Exception as e:  # noqa
        return default


def path_of(obj):
    return obj.get_path_name() if obj else None


def mesh_info(mesh):
    d = {}
    d["skeleton"] = path_of(safe(lambda: mesh.get_editor_property("skeleton")))
    d["physics_asset"] = path_of(safe(lambda: mesh.get_editor_property("physics_asset")))
    d["post_process_anim"] = path_of(safe(lambda: mesh.get_editor_property("post_process_anim_blueprint")))
    mats = safe(lambda: mesh.get_editor_property("materials"), []) or []
    d["materials"] = [{"slot": str(m.get_editor_property("material_slot_name")),
                       "material": path_of(m.get_editor_property("material_interface"))} for m in mats]
    sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    lods = safe(lambda: sub.get_lod_count(mesh), 0) or 0
    d["lods"] = lods
    d["lod_verts"] = [safe(lambda i=i: sub.get_num_verts(mesh, i), None) for i in range(lods)]
    d["lod_sections"] = [safe(lambda i=i: sub.get_num_sections(mesh, i), None) for i in range(lods)]
    d["morph_targets"] = [str(n) for n in (safe(lambda: mesh.get_all_morph_target_names(), []) or [])]
    d["sockets"] = [str(s.get_editor_property("socket_name")) + "@" + str(s.get_editor_property("bone_name"))
                    for s in (safe(lambda: [mesh.get_socket_by_index(i) for i in range(mesh.num_sockets())], []) or []) if s]
    b = safe(lambda: mesh.get_bounds())
    if b:
        d["bounds_extent"] = [round(b.box_extent.x, 1), round(b.box_extent.y, 1), round(b.box_extent.z, 1)]
        d["bounds_origin"] = [round(b.origin.x, 1), round(b.origin.y, 1), round(b.origin.z, 1)]
    ca = safe(lambda: mesh.get_editor_property("mesh_clothing_assets"), []) or []
    d["legacy_cloth_assets"] = [c.get_name() for c in ca if c]
    return d


def skeleton_info(skel):
    d = {}
    names = safe(lambda: [str(n) for n in unreal.SkeletonModifier().get_all_bone_names()], None)
    ref = safe(lambda: skel.get_reference_pose())
    if ref:
        d["bones"] = [str(n) for n in ref.get_bone_names()]
    d["bone_count"] = len(d.get("bones", []))
    return d


def mi_info(mi):
    d = {"parent": path_of(safe(lambda: mi.get_editor_property("parent")))}
    d["scalars"] = {str(n): safe(lambda n=n: round(mel.get_material_instance_scalar_parameter_value(mi, n), 4))
                    for n in (safe(lambda: mel.get_scalar_parameter_names(mi), []) or [])}
    vec = {}
    for n in (safe(lambda: mel.get_vector_parameter_names(mi), []) or []):
        c = safe(lambda n=n: mel.get_material_instance_vector_parameter_value(mi, n))
        vec[str(n)] = [round(c.r, 3), round(c.g, 3), round(c.b, 3), round(c.a, 3)] if c else None
    d["vectors"] = vec
    d["textures"] = {str(n): path_of(safe(lambda n=n: mel.get_material_instance_texture_parameter_value(mi, n)))
                     for n in (safe(lambda: mel.get_texture_parameter_names(mi), []) or [])}
    d["switches"] = {str(n): safe(lambda n=n: mel.get_material_instance_static_switch_parameter_value(mi, n))
                     for n in (safe(lambda: mel.get_static_switch_parameter_names(mi), []) or [])}
    return d


def mat_info(m):
    d = {}
    d["scalars"] = [str(n) for n in (safe(lambda: mel.get_scalar_parameter_names(m), []) or [])]
    d["vectors"] = [str(n) for n in (safe(lambda: mel.get_vector_parameter_names(m), []) or [])]
    d["textures"] = [str(n) for n in (safe(lambda: mel.get_texture_parameter_names(m), []) or [])]
    d["switches"] = [str(n) for n in (safe(lambda: mel.get_static_switch_parameter_names(m), []) or [])]
    d["blend_mode"] = str(safe(lambda: m.get_editor_property("blend_mode")))
    d["shading_model"] = str(safe(lambda: m.get_editor_property("shading_model")))
    return d


def tex_info(t):
    return {"size": [safe(lambda: t.blueprint_get_size_x()), safe(lambda: t.blueprint_get_size_y())],
            "virtual_texture": safe(lambda: bool(t.get_editor_property("virtual_texture_streaming"))),
            "srgb": safe(lambda: bool(t.get_editor_property("srgb"))),
            "compression": str(safe(lambda: t.get_editor_property("compression_settings"))),
            "lod_group": str(safe(lambda: t.get_editor_property("lod_group")))}


def anim_info(a):
    return {"skeleton": path_of(safe(lambda: a.get_editor_property("skeleton"))),
            "length": safe(lambda: round(a.get_play_length(), 3)),
            "root_motion": safe(lambda: bool(a.get_editor_property("enable_root_motion")))}


def bp_info(bp):
    d = {"parent": path_of(safe(lambda: bp.get_editor_property("parent_class")))}
    gen = safe(lambda: bp.generated_class())
    cdo = safe(lambda: unreal.get_default_object(gen)) if gen else None
    comps = []
    sds = safe(lambda: unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem))
    if sds:
        for h in (safe(lambda: sds.k2_gather_subobject_data_for_blueprint(bp), []) or []):
            data = safe(lambda h=h: sds.k2_find_subobject_data_from_handle(h))
            obj = safe(lambda data=data: unreal.SubobjectDataBlueprintFunctionLibrary.get_object(data)) if data else None
            if not obj:
                continue
            c = {"name": obj.get_name(), "class": obj.get_class().get_name()}
            for prop in ("skeletal_mesh_asset", "skeletal_mesh", "static_mesh", "anim_class", "cloth_asset", "leader_pose_component"):
                v = safe(lambda prop=prop: obj.get_editor_property(prop))
                if v:
                    c[prop] = path_of(v) if hasattr(v, "get_path_name") else str(v)
            ap = safe(lambda: obj.get_attach_parent())
            if ap:
                c["attach_parent"] = ap.get_name()
            sock = safe(lambda: str(obj.get_attach_socket_name()))
            if sock and sock != "None":
                c["socket"] = sock
            comps.append(c)
    d["components"] = comps
    return d


out = {"roots": ROOTS, "assets": []}
flt = unreal.ARFilter(package_paths=ROOTS, recursive_paths=True)
datas = reg.get_assets(flt)
unreal.log("N5 inventory: %d assets" % len(datas))
for ad in datas:
    cls = str(ad.asset_class_path.asset_name)
    rec = {"path": str(ad.package_name) + "." + str(ad.asset_name), "name": str(ad.asset_name), "class": cls}
    heavy = cls in ("SkeletalMesh", "Skeleton", "MaterialInstanceConstant", "Material", "AnimSequence", "BlendSpace",
                    "Blueprint", "AnimBlueprint", "PhysicsAsset", "ChaosClothAsset", "StaticMesh", "IKRigDefinition",
                    "IKRetargeter", "ControlRigBlueprint", "MaterialFunction", "SubsurfaceProfile", "World") or cls.startswith("Texture")
    # Only the N5 packs are opened in full; the older packs are listed with their meshes and skeletons.
    full = rec["path"].startswith("/Game/QuangPhan") or cls in ("SkeletalMesh", "Skeleton", "AnimBlueprint")
    if heavy and full and cls != "World":
        obj = safe(lambda: ad.get_asset())
        if obj:
            if cls == "SkeletalMesh":
                rec.update(mesh_info(obj))
            elif cls == "Skeleton":
                rec.update(skeleton_info(obj))
            elif cls == "MaterialInstanceConstant":
                rec.update(mi_info(obj))
            elif cls == "Material":
                rec.update(mat_info(obj))
            elif cls.startswith("Texture"):
                rec.update(tex_info(obj))
            elif cls in ("AnimSequence", "BlendSpace"):
                rec.update(anim_info(obj))
            elif cls == "AnimBlueprint":
                rec["skeleton"] = path_of(safe(lambda: obj.get_editor_property("target_skeleton")))
                rec["parent"] = path_of(safe(lambda: obj.get_editor_property("parent_class")))
            elif cls == "Blueprint":
                rec.update(bp_info(obj))
            elif cls == "StaticMesh":
                rec["tris"] = safe(lambda: obj.get_num_triangles(0))
                rec["materials"] = [path_of(m.get_editor_property("material_interface")) for m in (safe(lambda: obj.get_editor_property("static_materials"), []) or [])]
            elif cls == "ChaosClothAsset":
                rec["skeleton"] = path_of(safe(lambda: obj.get_editor_property("skeleton")))
                rec["physics_asset"] = path_of(safe(lambda: obj.get_editor_property("physics_asset")))
                rec["materials"] = [path_of(safe(lambda m=m: m.get_editor_property("material_interface"))) for m in (safe(lambda: obj.get_editor_property("materials"), []) or [])]
                rec["props"] = [p for p in dir(obj) if "lod" in p.lower() or "sim" in p.lower()][:30]
            elif cls == "PhysicsAsset":
                rec["bodies"] = safe(lambda: len(obj.get_editor_property("skeletal_body_setups")))
    out["assets"].append(rec)

# Plugins and renderer settings, as the engine sees them.
out["plugins"] = {}
for name in ("ChaosCloth", "ChaosClothAsset", "ChaosClothAssetEditor", "ChaosClothAssetEditorCore", "ChaosClothAssetDataflowNodes", "ModelingToolsEditorMode", "Dataflow"):
    out["plugins"][name] = safe(lambda name=name: bool(unreal.PluginBlueprintLibrary.is_plugin_mounted(name)))
out["virtual_textures"] = safe(lambda: unreal.SystemLibrary.get_console_variable_int_value("r.VirtualTextures"))

with open(os.path.join(OUT, "inventory_raw.json"), "w", encoding="utf-8") as f:
    json.dump(out, f, indent=1)
unreal.log("N5 inventory written: %d records" % len(out["assets"]))
