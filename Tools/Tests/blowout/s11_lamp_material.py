"""Stage 11 review 3: the door lamp's lit face on MI_Palette_Lamp (slot 0 of SM_SealWarn_DoorFace_On), then save.
Run through bridge_runpy.sh (out() prints)."""
import unreal
P = '/Game/Art/FirstPlayable/Meshes/SM_SealWarn_DoorFace_On'
m = unreal.load_asset(P)
lamp = unreal.load_asset('/Game/Art/FirstPlayable/Materials/MI_Palette_Lamp')
if lamp is None:
    hits = [a for a in unreal.EditorAssetLibrary.list_assets('/Game/Art', recursive=True) if a.endswith('MI_Palette_Lamp')]
    lamp = unreal.load_asset(hits[0].split('.')[0]) if hits else None
out('before %s' % [s.material_interface.get_name() for s in m.static_materials])
m.set_material(0, lamp)
ok = unreal.EditorAssetLibrary.save_asset(P, only_if_is_dirty=False)
out('after %s saved %s (lamp %s)' % ([s.material_interface.get_name() for s in m.static_materials], ok, lamp.get_path_name()))
