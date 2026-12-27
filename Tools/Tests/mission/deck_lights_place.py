"""Review 8 L1 (Docs/Art/EarthLaunch_DomeTerminal_Brief.md), editor-operator: 8 canopy downlight cans (SM_Field_CanopyCan) with a
Spot Light each under the Gate 3 deck canopy of Lvl_PassengerRun, tagged ShipExterior_Ground (the field's layer: moved with
the ground pose, hidden in Space/Depot). Editor world, not PIE. Re-running replaces DL_* actors. Does not save.
  import deck_lights_place as dl; dl.place(scale=1.0)       # scale multiplies every intensity (tuning)
  dl.set_scale(k)                                           # retune placed lights: I = k * 0.3 * L * h^2
"""
import math
import unreal

SUN_LUX = None          # read from the level's DirectionalLight
ROWS = {'A': -320.0, 'B': 150.0}
YS = [-250.0, 117.0, 483.0, 850.0]
SHADOWED = ('A4', 'B2')  # nearest the console (-326, 909) and the queue / bag drop
DECK_Z = 35.0
LIGHT_DROP = 4.5         # the can's Light socket below its pivot


def log(m):
    unreal.log('[DeckLights] ' + m)


def soffit_z(y):
    """The canopy underside over the deck, measured by trace (z 573 at y -300 down to 499 at y 1000)."""
    return 573.0 - (y + 300.0) * (74.0 / 1300.0)


def _acts():
    return unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()


def sun_lux():
    for a in _acts():
        if a.get_class().get_name() == 'DirectionalLight':
            return a.get_component_by_class(unreal.DirectionalLightComponent).get_editor_property('intensity')
    return 6.0


def candela(h_m, scale):
    return scale * 0.3 * sun_lux() * h_m * h_m


def place(scale=1.0):
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in _acts():
        if a.get_actor_label().startswith('DL_'):
            eas.destroy_actor(a)
    mesh = unreal.load_asset('/Game/Art/FirstPlayable/Meshes/SM_Field_CanopyCan')
    for r, x in ROWS.items():
        for i, y in enumerate(YS):
            n = '%s%d' % (r, i + 1)
            z = soffit_z(y)
            can = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z), unreal.Rotator(0, 0, 0))
            can.set_actor_label('DL_Can_' + n)
            smc = can.static_mesh_component
            smc.set_mobility(unreal.ComponentMobility.MOVABLE)
            smc.set_static_mesh(mesh)
            smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            smc.set_editor_property('cast_shadow', False)
            can.tags = [unreal.Name('ShipExterior_Ground')]
            can.set_folder_path('Field/DeckLights')
            sp = eas.spawn_actor_from_class(unreal.SpotLight, unreal.Vector(x, y, z - LIGHT_DROP), unreal.Rotator(roll=0, pitch=-90, yaw=0))
            sp.set_actor_label('DL_Spot_' + n)
            lc = sp.spot_light_component
            lc.set_mobility(unreal.ComponentMobility.MOVABLE)
            lc.set_editor_property('intensity_units', unreal.LightUnits.CANDELAS)
            h = (z - LIGHT_DROP - DECK_Z) / 100.0
            lc.set_editor_property('intensity', candela(h, scale))
            lc.set_editor_property('use_temperature', False)
            lc.set_editor_property('light_color', unreal.Color(r=255, g=246, b=216, a=255))
            lc.set_editor_property('inner_cone_angle', 35.0)
            lc.set_editor_property('outer_cone_angle', 60.0)
            lc.set_editor_property('attenuation_radius', 900.0)
            lc.set_editor_property('source_radius', 18.0)
            lc.set_editor_property('cast_shadows', n in SHADOWED)
            sp.tags = [unreal.Name('ShipExterior_Ground')]
            sp.set_folder_path('Field/DeckLights')
            log('%s can (%.0f,%.0f,%.0f) spot h %.2f m I %.1f cd shadows %s' % (n, x, y, z, h, candela(h, scale), n in SHADOWED))


def set_scale(scale):
    for a in _acts():
        if a.get_actor_label().startswith('DL_Spot_'):
            lc = a.spot_light_component
            h = (a.get_actor_location().z - DECK_Z) / 100.0
            lc.set_editor_property('intensity', candela(h, scale))
    log('scale %.2f (sun %.2f lux)' % (scale, sun_lux()))


def set_scales(scales):
    """Per can: {'A1': 0.03, ...}; cans not named keep their intensity. The ship end of the deck already reads ~100 grey
    from the open sky, the terminal end ~50, so the cans are tuned by measurement, not one factor."""
    for a in _acts():
        lab = a.get_actor_label()
        if lab.startswith('DL_Spot_') and lab[8:] in scales:
            lc = a.spot_light_component
            h = (a.get_actor_location().z - DECK_Z) / 100.0
            lc.set_editor_property('intensity', candela(h, scales[lab[8:]]))
            log('%s scale %.3f I %.2f cd' % (lab[8:], scales[lab[8:]], candela(h, scales[lab[8:]])))
