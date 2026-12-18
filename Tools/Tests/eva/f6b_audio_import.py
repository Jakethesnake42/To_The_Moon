# F6b sounds (Art/Audio/README.md rows "F6b"): import the 13 WAVs from Art/Audio/SFX to /Game/Audio/SFX, set Looping,
# the attenuation (ATT_SFX_Small / _Medium) and the starting volume from the README's setup suggestions, and copy the sound
# class of an existing wave (SFX_BoltClunk). Re-runnable: an existing wave is re-imported in place. Saves the waves.
#   Tools/Tests/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_audio_import.py 120
import unreal
SRC = 'C:/Users/Mulli/Projects/To_the_Moon/Art/Audio/SFX/'
DST = '/Game/Audio/SFX'
SMALL = ('MagClamps', 'Scrape', 'JunkPeel', 'LanyardBonk_01', 'LanyardBonk_02')
MEDIUM = ('MalletClang_01', 'MalletClang_02', 'MalletClang_03', 'PlateSnap', 'PlateBlownOff', 'RivetGun', 'RivetDone',
          'PryCreak')
VOL = {'RivetGun': 0.6, 'Scrape': 0.5, 'PryCreak': 0.5, 'LanyardBonk_01': 0.6, 'LanyardBonk_02': 0.6}
LOOP = ('PryCreak',)
att = {'S': unreal.load_asset('/Game/Audio/ATT_SFX_Small'), 'M': unreal.load_asset('/Game/Audio/ATT_SFX_Medium')}
ref = unreal.load_asset(DST + '/SFX_BoltClunk')
cls = ref.get_editor_property('sound_class_object') if ref else None
tasks = []
for n in SMALL + MEDIUM:
    t = unreal.AssetImportTask()
    t.filename = SRC + 'SFX_%s.wav' % n
    t.destination_path = DST
    t.destination_name = 'SFX_' + n
    t.replace_existing = True
    t.automated = True
    t.save = False
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for n in SMALL + MEDIUM:
    w = unreal.load_asset('%s/SFX_%s' % (DST, n))
    if w is None:
        out('ERROR SFX_%s not imported' % n)
        continue
    w.set_editor_property('looping', n in LOOP)
    w.set_editor_property('volume', VOL.get(n, 1.0))
    w.set_editor_property('attenuation_settings', att['S' if n in SMALL else 'M'])
    if cls:
        w.set_editor_property('sound_class_object', cls)
    unreal.EditorAssetLibrary.save_loaded_asset(w)
    out('SFX_%-15s %.2f s loop %s vol %.2f att %s class %s' % (n, w.get_editor_property('duration'), w.get_editor_property('looping'),
        w.get_editor_property('volume'), w.get_editor_property('attenuation_settings').get_name(), cls.get_name() if cls else None))
