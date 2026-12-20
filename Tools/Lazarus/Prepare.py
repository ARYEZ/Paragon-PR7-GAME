"""Run once in a fresh isolated project's Unreal Python editor. Never imports Fab data."""

import json
from pathlib import Path
import unreal as ue

src = (
    Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))
    / "Lazarus01"
)
dest = "/Game/PWLazarus01"
lib = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
edit = ue.MaterialEditingLibrary
prop = ue.MaterialProperty


def asset(name, ext):
    task = ue.AssetImportTask()
    task.set_editor_property("filename", str(src / (name + ext)))
    task.set_editor_property("destination_path", dest)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", False)
    task.set_editor_property("save", True)
    tools.import_asset_tasks([task])
    obj = lib.load_asset(dest + "/" + name)
    if not obj:
        raise RuntimeError("Import failed for " + name)
    return obj


def prepare():
    if lib.does_directory_exist(dest):
        raise RuntimeError("Use an empty preview content folder. No overwrite.")
    palette = json.loads((src / "palette.json").read_text())
    if len(palette) != 24 or (src / "Institute.bin").read_bytes()[:4] != b"LAZ1":
        raise RuntimeError("Need complete Institute 01 kit.")
    maps = {}
    for tex in sorted({p[1] for p in palette.values() if p[1]}):
        for suffix in ["diff", "rough", "nor_gl"]:
            name = tex + "_" + suffix
            image = asset(name, ".jpg")
            if suffix != "diff":
                image.set_editor_property("srgb", False)
                if suffix == "nor_gl":
                    image.set_editor_property(
                        "compression_settings",
                        ue.TextureCompressionSettings.TC_NORMALMAP,
                    )
                    image.set_editor_property("flip_green_channel", True)
                else:
                    image.set_editor_property(
                        "compression_settings", ue.TextureCompressionSettings.TC_MASKS
                    )
            else:
                image.set_editor_property(
                    "compression_settings", ue.TextureCompressionSettings.TC_DEFAULT
                )
                image.set_editor_property("srgb", True)
            if not lib.save_loaded_asset(image, False):
                raise RuntimeError(name)
            maps[tex, suffix] = image

    for i, (label, (hexcolor, tex, power)) in enumerate(palette.items()):
        name = "M_LAZ_%02d" % i
        m = tools.create_asset(name, dest, ue.Material, ue.MaterialFactoryNew())
        if not m:
            raise RuntimeError(name)

        def node(cls, x, y):
            return edit.create_material_expression(m, cls, x, y)

        def plug(n, slot, p):
            if not edit.connect_material_property(n, slot, p):
                raise RuntimeError(label + " connection")

        def value(v, p, y):
            n = node(ue.MaterialExpressionConstant, -360, y)
            n.set_editor_property("r", v)
            plug(n, "", p)

        def sample(key, sampler, y):
            n = node(ue.MaterialExpressionTextureSample, -910, y)
            n.set_editor_property("texture", maps[tex, key])
            n.set_editor_property("sampler_type", sampler)
            return n

        tint = node(ue.MaterialExpressionConstant3Vector, -900, -580)
        rgb = [(v / 255) ** 2.2 for v in bytes.fromhex(hexcolor)]
        if tex:
            rgb = [v * 1.55 + 0.035 for v in rgb]
        if power:
            rgb = [v * power for v in rgb]
        tint.set_editor_property("constant", ue.LinearColor(*rgb, 1.0))
        if tex:
            mul = node(ue.MaterialExpressionMultiply, -350, -310)
            diff = sample("diff", ue.MaterialSamplerType.SAMPLERTYPE_COLOR, -310)
            if not edit.connect_material_expressions(
                diff, "RGB", mul, "A"
            ) or not edit.connect_material_expressions(tint, "", mul, "B"):
                raise RuntimeError(label)
            plug(mul, "", prop.MP_BASE_COLOR)
            plug(
                sample("rough", ue.MaterialSamplerType.SAMPLERTYPE_MASKS, 10),
                "R",
                prop.MP_ROUGHNESS,
            )
            plug(
                sample("nor_gl", ue.MaterialSamplerType.SAMPLERTYPE_NORMAL, 340),
                "RGB",
                prop.MP_NORMAL,
            )
        elif power:
            plug(tint, "", prop.MP_EMISSIVE_COLOR)
        else:
            plug(tint, "", prop.MP_BASE_COLOR)
            value(0.14 if label == "water" else 0.46, prop.MP_ROUGHNESS, 130)
        if label in ("iron", "brass"):
            value(0.65, prop.MP_METALLIC, 500)
        edit.recompile_material(m)
        if not lib.save_loaded_asset(m, False):
            raise RuntimeError(name)

    for i in [2, 3, 5, 8]:
        wav = asset("Room" + str(i), ".wav")
        wav.set_editor_property("looping", True)
        if not lib.save_loaded_asset(wav, False):
            raise RuntimeError("Loop save failed")
    ue.log("Lazarus 01 ready: 24 surfaces, 27 texture maps, four original loops.")


prepare()

# Sicka pack layouts vary by release. Only inspect static mesh metadata.
# The runtime checks the bounds and installed material slots before placement.
import re

root = "/Game/Sicka_EnvPack2"
categories = {
    "terminal": ("terminal", "monitor", "computer", "console"),
    "crate": ("crate", "container", "supplybox"),
    "column": ("column", "pillar"),
    "tank": ("canister", "barrel", "cylinder", "tank"),
    "rack": ("server", "locker", "cabinet"),
}
found = []
if lib.does_directory_exist(root):
    for path in sorted(lib.list_assets(root, recursive=True, include_folder=False)):
        meta = lib.find_asset_data(path)
        if str(meta.asset_class_path.asset_name) != "StaticMesh":
            continue
        name = str(meta.asset_name).lower()
        if re.search("collision|proxy|lod[0-9]|ucx|broken|debris", name):
            continue
        for key, words in categories.items():
            if key == "column" and "ancient" not in path.lower():
                continue
            if key != "column" and "scifi" not in re.sub("[^a-z]", "", path.lower()):
                continue
            if any(w in name for w in words):
                found.append(key + " " + path)
                break
(src / "LocalCandidates.txt").write_text("\n".join(found), encoding="utf-8")
ue.log("Sicka mesh candidates for local review: %d" % len(found))
