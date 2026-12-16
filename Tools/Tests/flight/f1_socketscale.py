# Sets every SM_FlightDeck_* socket relative scale to 1 (FBX empties import at x100) and saves the meshes. Run through bridge_runpy.sh after a FlightDeck import.
import unreal
eal = unreal.EditorAssetLibrary
names = [a.split('.')[0].split('/')[-1] for a in eal.list_assets('/Game/Art/FirstPlayable/Meshes', recursive=False) if 'SM_FlightDeck_' in a]
fixed = []
for n in sorted(set(names)):
    m = unreal.load_asset('/Game/Art/FirstPlayable/Meshes/' + n)
    smc = unreal.StaticMeshComponent(); smc.set_static_mesh(m)
    socks = [m.find_socket(s) for s in smc.get_all_socket_names()]
    k = 0
    for s in socks:
        if s and abs(s.relative_scale.x-1)+abs(s.relative_scale.y-1)+abs(s.relative_scale.z-1) > 0.003:
            s.set_editor_property('relative_scale', unreal.Vector(1,1,1)); k += 1
    if k:
        m.modify(); eal.save_loaded_asset(m, False); fixed.append('%s:%d' % (n, k))
out('socket scale -> 1: %s' % fixed)
