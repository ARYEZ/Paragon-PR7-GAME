# Brings the wav files made by Tools/make_sounds.py (in Saved/Sounds) into the game as Content/PW/Sounds/S_<name>.
# Run it inside Unreal; how is written at the top of make_sounds.py.
import os
import unreal as u

# PW_SOUNDS=Licensed brings in the mixes of Tools/make_licensed_sounds.py instead: Saved/SoundsLicensed to
# Content/PW/SoundsLicensed, a folder that git ignores.
kind = os.environ.get('PW_SOUNDS', '')
SRC = os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()), 'Sounds' + kind)
DST = '/Game/PW/Sounds' + kind
only = os.environ.get('PW_ONLY', '')  # set to the start of a name to bring in just those
names = sorted(f[:-4] for f in os.listdir(SRC) if f.endswith('.wav') and f.startswith(only))
tasks = []
for name in names:
    task = u.AssetImportTask()
    task.filename = os.path.join(SRC, name + '.wav')
    task.destination_path = DST
    task.destination_name = 'S_' + name
    task.automated = True
    task.replace_existing = True
    task.save = False
    factory = u.SoundFactory()
    factory.set_editor_property('auto_create_cue', False)
    task.factory = factory
    tasks.append(task)
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
made = 0
for name in names:
    path = DST + '/S_' + name
    wave = u.load_asset(path)
    if not wave:
        u.log_error('Not imported: ' + name)
        continue
    wave.set_editor_property('looping', name.endswith('Loop'))
    made += u.EditorAssetLibrary.save_asset(path, False)
u.log('PW sounds imported: %d of %d' % (made, len(names)))
