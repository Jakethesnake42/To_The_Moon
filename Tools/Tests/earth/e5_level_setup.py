"""Earth launch E5 level setup (editor world, the open level; run on Lvl_CargoRun and Lvl_PassengerRun, then save):
set the ExteriorRoot's Sky.SpaceSkyMaterial to MI_Sky_Space if empty, and make sure the height fog and the sky
atmosphere do NOT carry ShipExterior_Ground (coordinator call, 20 Dec). The Ground tag kept the fog on through the taxi
and the climb (the cabin fills with blue fog at about 300 m), and the atmosphere hidden in space put up the engine's
"sky light with real-time capture ... requires at least a SkyAtmosphere component" warning. The fog keeps its
ShipExterior_Dock tag; the atmosphere stays untagged (on in space). The DirectionalLight and SkyLight are never tagged.
APPLY=False only reports."""
import unreal
APPLY = globals().get('APPLY', True)
TAG = 'ShipExterior_Ground'
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
lines = ['level %s' % w.get_name()]
for a in eas.get_all_level_actors():
    cls = a.get_class().get_name()
    if cls in ('ExponentialHeightFog', 'SkyAtmosphere', 'DirectionalLight', 'SkyLight'):
        tags = [str(t) for t in a.tags]
        act = ''
        if TAG in tags and APPLY:
            a.modify()
            a.tags = [t for t in a.tags if str(t) != TAG]
            act = ' -> untagged, now %s' % [str(t) for t in a.tags]
        lines.append('  %s (%s) label %s tags %s hidden %s%s' % (a.get_name(), cls, a.get_actor_label(), tags, a.is_hidden_ed(), act))
    if 'ExteriorRoot' in cls:
        sky = a.get_editor_property('sky')
        cur = sky.get_editor_property('space_sky_material')
        act = ''
        if cur is None and APPLY:
            a.modify()
            sky.set_editor_property('space_sky_material', unreal.load_asset('/Game/Art/FirstPlayable/Materials/MI_Sky_Space'))
            a.set_editor_property('sky', sky)
            act = ' -> set %s' % a.get_editor_property('sky').get_editor_property('space_sky_material').get_name()
        lines.append('  %s (%s) SpaceSkyMaterial %s%s' % (a.get_name(), cls, cur.get_name() if cur else None, act))
out('\n'.join(lines))
