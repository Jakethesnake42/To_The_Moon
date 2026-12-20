"""Earth launch E5 art placement (Art/FirstPlayable/README.md "Earth launch E5", Import and placement 4-6) in the open level.
Idempotent: deletes every actor labelled E5_* first. Run with bridge_runpy.sh in the editor (not in PIE). Prints E5 lines.

- E5_SkyDome: engine Sphere round the field (6 km radius), MI_Sky_Field, ground layer.
- E5_CloudDeck: 130 puffs at 1,200-1,600 m over the climb (build_earthsky.py's own random.Random(81) draws, same order),
  and E5_CloudHigh: the 10 fair-weather puffs at 1,500 m seen from the gate. One actor each, an ISM per puff mesh
  (the ground layer moves every tagged actor every frame, so 2 actors, not 140), instances in the field frame.
- E5_PunchShell: SM_Cloud_PunchShell on EVA_ShipExt_Hull at (0,0,0), hidden in game, CustomDepth stencil 1.
- E5_PPV_WhiteOut: unbound PPV, MI_PP_WhiteOut blendable (weight 1, WhiteAlpha 0 in the MI).
- E5_OriginEarth: SM_Origin_Earth + SM_Origin_CloudSea component at (0,0,0), tag ShipExterior_Origin, hidden in game,
  parked under the field (the code sets its transform).
Frames as e2_place_field.py: Blender preview (bx, by, bz) -> field (fx = bx - FX0 - 9, fy = -by, h = bz), yaw t -> -t."""
import unreal, math, random

F = '/Game/Art/FirstPlayable/Meshes/'
MAT = '/Game/Art/FirstPlayable/Materials/'
TAG = 'ShipExterior_Ground'
FX0 = -20000.0
DOME_SCALE = 12000.0          # engine Sphere is 100 cm across: 12000 = 6 km radius
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary

def log(s):
    out('E5 ' + s)

for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith('E5_'):
        eas.destroy_actor(a)
acts = eas.get_all_level_actors()
root = [a for a in acts if a.get_class().get_name() == 'ShipExteriorRoot'][0]
hull = [a for a in acts if a.get_actor_label() == 'EVA_ShipExt_Hull'][0]
RT = root.get_actor_transform()
RYAW = root.get_actor_rotation().yaw
C = root.get_editor_property('ground_contact_point_cm')

def fw(fx, fy, h=0.0):
    return RT.transform_location(unreal.Vector(C.x + fx * 100.0, C.y + fy * 100.0, C.z + h))

def quiet(c):
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_collision_profile_name('NoCollision')
    c.set_editor_property('cast_shadow', False)
    c.set_editor_property('affect_distance_field_lighting', False)

def sma(label, mesh, loc, rot, folder, tags):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
    c = a.static_mesh_component
    c.set_static_mesh(unreal.load_asset(mesh) if isinstance(mesh, str) else mesh)
    quiet(c)
    a.set_actor_label(label)
    a.tags = [unreal.Name(t) for t in tags]
    a.set_folder_path(folder)
    return a

def add_comp(actor, cls, name):
    h, fail = sds.add_new_subobject(unreal.AddNewSubobjectParams(
        parent_handle=sds.k2_gather_subobject_data_for_instance(actor)[0], new_class=cls, blueprint_context=None))
    sds.rename_subobject(h, unreal.Text(name))
    return SDL.get_object(SDL.get_data(h))

# 4. the sky dome
dome = sma('E5_SkyDome', '/Engine/BasicShapes/Sphere', fw(0, 0, 0), unreal.Rotator(0.0, 0.0, RYAW), 'EarthField', [TAG])
dome.set_actor_scale3d(unreal.Vector(DOME_SCALE, DOME_SCALE, DOME_SCALE))
dc = dome.static_mesh_component
dc.set_material(0, unreal.load_asset(MAT + 'MI_Sky_Field'))
dc.set_editor_property('cast_shadow', False)
for p in ('affect_dynamic_indirect_lighting', 'affect_indirect_lighting_while_hidden'):
    try:
        dc.set_editor_property(p, False)
    except Exception:
        pass

# the cloud deck, the Blender preview's draws in order
rnd = random.Random(81)
deck, high = [], []
cx, cy = FX0 + 900.0, 0.0
for i in range(130):
    a_, r_ = rnd.random() * 2 * math.pi, 120 + 2600 * math.sqrt(rnd.random())
    bx, by = cx + r_ * math.cos(a_), cy + r_ * math.sin(a_)
    bz = 1200.0 + 400.0 * rnd.random()
    yw = rnd.random() * 360
    sc = 1.2 + 2.4 * rnd.random()
    deck.append(('SM_CloudPuff_%02d' % (1 + i % 4), bx, by, bz, yw, sc))
for i in range(10):
    bx = FX0 + 300 + rnd.uniform(-2500, 2500)
    by = rnd.uniform(-2500, 2500)
    yw = rnd.random() * 360
    high.append(('SM_CloudPuff_%02d' % (1 + i % 4), bx, by, 1500.0, yw, 1.0))

def cloud_actor(label, lst):
    a = sma(label, None, fw(0, 0, 0), unreal.Rotator(0.0, 0.0, RYAW), 'EarthSky', [TAG])
    a.static_mesh_component.set_editor_property('visible', False)
    isms = {}
    for nm, bx, by, bz, yw, sc in lst:
        if nm not in isms:
            ism = add_comp(a, unreal.InstancedStaticMeshComponent, 'ISM_' + nm[3:])
            ism.set_static_mesh(unreal.load_asset(F + nm))
            quiet(ism)
            isms[nm] = ism
        fx, fy = bx - FX0 - 9.0, -by
        isms[nm].add_instance(unreal.Transform(unreal.Vector(fx * 100, fy * 100, bz * 100), unreal.Rotator(0, 0, -yw),
                                               unreal.Vector(sc, sc, sc)), False)
    return a, isms

dk, _ = cloud_actor('E5_CloudDeck', deck)
hi, _ = cloud_actor('E5_CloudHigh', high)
log('dome scale %g at %s; deck %d puffs (h %.0f-%.0f m), high %d' % (DOME_SCALE, dome.get_actor_location(), len(deck),
    min(d[3] for d in deck), max(d[3] for d in deck), len(high)))

# 5. the punch shell on the hull, and the white-out PPV
sh = sma('E5_PunchShell', F + 'SM_Cloud_PunchShell', hull.get_actor_location(), hull.get_actor_rotation(), 'ShipGear', [])
sh.attach_to_actor(hull, '', unreal.AttachmentRule.SNAP_TO_TARGET, unreal.AttachmentRule.SNAP_TO_TARGET,
                   unreal.AttachmentRule.KEEP_RELATIVE, False)
sh.set_actor_relative_location(unreal.Vector(0, 0, 0), False, False)
sh.set_actor_relative_rotation(unreal.Rotator(0, 0, 0), False, False)
sc_ = sh.static_mesh_component
sc_.set_editor_property('render_custom_depth', True)
sc_.set_editor_property('custom_depth_stencil_value', 1)
sh.set_actor_hidden_in_game(True)

ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, -1900, 300), unreal.Rotator(0, 0, 0))
ppv.set_actor_label('E5_PPV_WhiteOut')
ppv.tags = [unreal.Name('PPV_WhiteOut')]
ppv.set_folder_path('EarthSky')
ppv.set_editor_property('unbound', True)
ppv.set_editor_property('blend_weight', 1.0)
s = ppv.get_editor_property('settings')
s.set_editor_property('weighted_blendables', unreal.WeightedBlendables(
    array=[unreal.WeightedBlendable(weight=1.0, object=unreal.load_asset(MAT + 'MI_PP_WhiteOut'))]))
ppv.set_editor_property('settings', s)

# 6. the Origin Earth (one actor, the cloud sea a component at 0,0,0), parked 60 m under the field
eo = sma('E5_OriginEarth', F + 'SM_Origin_Earth', fw(0, 0, -6000.0), unreal.Rotator(0, 0, 0), 'EarthSky', ['ShipExterior_Origin'])
cs = add_comp(eo, unreal.StaticMeshComponent, 'CloudSea')
cs.set_static_mesh(unreal.load_asset(F + 'SM_Origin_CloudSea'))
quiet(cs)
eo.set_actor_hidden_in_game(True)
# keep the height fog off the dome (it darkened the dome's lower band to (108,151,186)): fog stops at 5.5 km, the hills
# (2.6-4.4 km) and the cloud deck stay fogged
for f in [a for a in eas.get_all_level_actors() if a.get_class().get_name() == 'ExponentialHeightFog']:
    f.component.set_editor_property('fog_cutoff_distance', DOME_SCALE * 50.0 - 50000.0)
    log('fog %s cutoff %.0f m' % (f.get_actor_label(), f.component.get_editor_property('fog_cutoff_distance') / 100.0))
log('shell on %s rel %s stencil %d; PPV blendables %d; origin at %s comps %d' % (
    sh.get_attach_parent_actor().get_actor_label(), sh.root_component.get_editor_property('relative_location'),
    sc_.get_editor_property('custom_depth_stencil_value'),
    len(ppv.get_editor_property('settings').get_editor_property('weighted_blendables').array),
    eo.get_actor_location(), len(eo.get_components_by_class(unreal.StaticMeshComponent))))
