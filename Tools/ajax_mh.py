"""UE 5.8 editor only. Select one closed, clothed adult MetaHuman Character.
Duplicate and customize locally. No account requests, uploads or source changes.
"""
import unreal as ue

ROOT = "/Game/PW/AjaxMH"
DESIGN = ROOT + "/MHC_Ajax"
VIOLET = ue.LinearColor(0.46, 0.15, 0.94, 1.0)
INK = ue.LinearColor(0.009, 0.006, 0.014, 1.0)
LIB = ue.EditorAssetLibrary


def fields(obj, predicate):
    # Exposed struct fields differ across plugin revisions.
    for name in dir(obj):
        if name.startswith("_") or not predicate(name):
            continue
        try:
            value = getattr(obj, name)
        except Exception:
            continue
        if value is not None and not callable(value):
            yield name, value


def edit(obj, values):
    changed = []
    for name, old in fields(obj, lambda n: n in values):
        try:
            setattr(obj, name, values[name])
            changed.append(name)
        except Exception as exc:
            ue.log_warning("Ajax skipped " + name + " " + str(exc))
    return changed


def design():
    selected = ue.EditorUtilityLibrary.get_selected_assets()
    if len(selected) != 1 or not isinstance(selected[0], ue.MetaHumanCharacter):
        raise RuntimeError("Select exactly one clothed MetaHuman Character preset copy.")
    if LIB.does_asset_exist(DESIGN):
        raise RuntimeError("MHC_Ajax already exists. Preserve it and continue in Creator.")
    if not LIB.does_directory_exist(ROOT):
        LIB.make_directory(ROOT)
    character = LIB.duplicate_asset(selected[0].get_path_name(), DESIGN)
    if not character or character.get_path_name().split(".")[0] != DESIGN:
        raise RuntimeError("Could not create an isolated Ajax design.")
    eyes = character.eyes_settings
    count = 0
    for name, eye in fields(eyes, lambda n: "eye" in n or "left" in n or "right" in n):
        if not hasattr(eye, "iris"):
            continue
        iris = eye.iris
        changes = edit(iris, {"global_tint": VIOLET, "global_saturation": 0.9,
                              "limbal_ring_color": INK, "limbal_ring_size": 0.22})
        if changes:
            eye.iris = iris
            setattr(eyes, name, eye)
            count += 1
            ue.log("Ajax " + name + " " + ", ".join(changes))
    character.eyes_settings = eyes
    makeup = character.makeup_settings
    applied = []
    for name, part in fields(makeup, lambda n: "eye" in n or "liner" in n or "mascara" in n):
        changes = edit(part, {"apply_eye_makeup": True, "apply_eyeliner": True,
                              "apply_eye_shadow": True, "apply_eyeshadow": True,
                              "apply_mascara": True, "color": INK, "primary_color": INK,
                              "secondary_color": ue.LinearColor(.043, .019, .055, 1.0),
                              "intensity": .88, "opacity": .92, "roughness": .62})
        if changes:
            setattr(makeup, name, part)
            applied.extend(name + "." + key for key in changes)
    character.makeup_settings = makeup
    if not LIB.save_loaded_asset(character, only_if_is_dirty=False):
        raise RuntimeError("Could not save the local character.")
    ue.log("Ajax eye groups edited %d. Makeup fields %s" % (count, ", ".join(applied)))
    if not count or not applied:
        ue.log_warning("Incomplete look. Set violet irises and smoky black eyes manually in Creator.")
    ue.get_editor_subsystem(ue.AssetEditorSubsystem).open_editor_for_assets([character])


def assemble():
    # Run separately after checking wardrobe, rig and texture readiness.
    character = LIB.load_asset(DESIGN)
    if not character or LIB.does_asset_exist(ROOT + "/BP_Ajax"):
        raise RuntimeError("Missing design or an existing assembly. No overwrite.")
    output = ROOT + "/Optimized"
    if LIB.does_directory_exist(output):
        raise RuntimeError("Assembly folder exists. Inspect it before any further build.")
    subsystem = ue.get_editor_subsystem(ue.MetaHumanCharacterEditorSubsystem)
    opened_here = not subsystem.is_object_added_for_editing(character)
    if opened_here and not subsystem.try_add_object_to_edit(character):
        raise RuntimeError("Could not register MHC_Ajax.")
    try:
        params = ue.MetaHumanCharacterEditorBuildParameters()
        params.pipeline_type = ue.MetaHumanDefaultPipelineType.OPTIMIZED
        params.pipeline_quality = ue.MetaHumanQualityLevel.MEDIUM
        params.absolute_build_path = output
        params.enable_wardrobe_item_validation = True
        if subsystem.build_meta_human(character, params) is False:
            raise RuntimeError("Assembly failed. Inspect local Creator diagnostics.")
    finally:
        if opened_here:
            subsystem.remove_object_to_edit(character)


if __name__ == "__main__":
    design()
