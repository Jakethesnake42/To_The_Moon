"""Earth launch E5 art placement (Art/FirstPlayable/README.md "Earth launch E5", Import and placement 4-6) in the open level.
Idempotent: deletes every actor labelled E5_* first. Run with bridge_runpy.sh in the editor (not in PIE). Prints E5 lines.

- E5_SkyDome: engine Sphere round the field (6 km radius), MI_Sky_Field, ground layer.
- E5_CloudDeck: 130 puffs where the climb punches it (Review 4: x 3,300-4,300 m down the runway, +-1,500 m about its line (E6),
  base 1,200-1,600 m; 14 straddle the AUTO climb line, 6 sit on the line at the 1,200 m base for hand-flown climbs),
  and E5_CloudHigh: 10 big puffs (scale 2.5-3.6) round the gate's open horizon. One actor each, an ISM per puff mesh
  (the ground layer moves every tagged actor every frame, so 2 actors, not 140), instances in the field frame.
- E5_PunchShell: SM_Cloud_PunchShell on EVA_ShipExt_Hull at (0,0,0), hidden in game, CustomDepth stencil 1.
- E5_PPV_WhiteOut: unbound PPV, MI_PP_WhiteOut blendable (weight 1, WhiteAlpha 0 in the MI).
- E5_OriginEarth: SM_Origin_Earth + SM_Origin_CloudSea component at (0,0,0), tag ShipExterior_Origin, hidden in game,
  parked under the field (the code sets its transform).
Field frame as e2_place_field.py (field metres from the ground contact point, +X down the runway; fw())."""
import unreal, math, random

F = '/Game/Art/FirstPlayable/Meshes/'
MAT = '/Game/Art/FirstPlayable/Materials/'
TAG = 'ShipExterior_Ground'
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

# The cloud deck (Review 4, 20 Dec 2026): moved off the gate to where the climb punches it. On AUTO the mains punch it at
# field (3667, -323) m (1,200 m) and top out at (4319, -323) (1,500 m, 25 deg climb); by hand the punch ranges 3315-4033
# along the runway line y = -322.5 (ShipNavTakeoff "Where she punches the clouds"). Field metres, h = puff base (the
# puff meshes sit on their pivot: 66 x 45 x 12-23 m at scale 1).
RUNWAY_Y = -322.5
PUNCH_X, TOP_X, PUNCH_H, TOP_H = 3667.0, 4319.0, 1200.0, 1500.0
PUFF_H = {1: 18.6, 2: 14.8, 3: 22.9, 4: 12.0}
rnd = random.Random(81)
deck, high = [], []
def auto_alt(x):
    return PUNCH_H + (x - PUNCH_X) * (TOP_H - PUNCH_H) / (TOP_X - PUNCH_X)
# 14 puffs straddling the AUTO climb line from the punch to the top: the mains' path runs through each one
for k in range(14):
    n = 1 + len(deck) % 4
    x = PUNCH_X + k * (TOP_X - PUNCH_X) / 13.0
    sc = rnd.uniform(2.4, 3.4)
    deck.append((n, x + rnd.uniform(-15, 15), RUNWAY_Y + rnd.uniform(-25, 25), auto_alt(x) - rnd.uniform(0.3, 0.6) * PUFF_H[n] * sc, rnd.random() * 360, sc))
# 6 low puffs on the runway line at the 1,200 m deck base, where a hand-flown climb punches it (3315 to 4033)
for k in range(6):
    n = 1 + len(deck) % 4
    sc = rnd.uniform(2.6, 3.6)
    deck.append((n, 3330.0 + k * 140.0 + rnd.uniform(-30, 30), RUNWAY_Y + rnd.uniform(-40, 40), PUNCH_H - rnd.uniform(0.4, 0.7) * PUFF_H[n] * sc, rnd.random() * 360, sc))
# the rest of the deck: x 3,300-4,300, y +-1,500 m about the runway line (E6: was +-700, so it reads as a layer from
# the gate), base 1,200-1,600 m, scale 3.0-3.6 (E6: was 1.2-3.6). Same draws per puff, so E5_CloudHigh is unchanged.
# e6_cloud_spread.py rebuilds only E5_CloudDeck's instances with this list.
while len(deck) < 130:
    n = 1 + len(deck) % 4
    deck.append((n, rnd.uniform(3300.0, 4300.0), RUNWAY_Y + rnd.uniform(-1500.0, 1500.0), rnd.uniform(1200.0, 1600.0) - 0.4 * PUFF_H[n] * 2.4,
                 rnd.random() * 360, rnd.uniform(3.0, 3.6)))
# 10 big fair-weather puffs round the gate's horizon, spread over the 240 deg the terminal doesn't hide (world yaw
# 150-390; the terminal fills world yaw 30-150 from the gate deck), 2.8-4.2 km out, 1,350-1,650 m up, scale 2.5-3.6
for i in range(10):
    n = 1 + i % 4
    wyaw = 150.0 + (i + 0.5) * 24.0 + rnd.uniform(-6, 6)
    fa = math.radians(wyaw - RYAW)
    dist = rnd.uniform(2800.0, 4200.0)
    high.append((n, dist * math.cos(fa), dist * math.sin(fa), rnd.uniform(1350.0, 1650.0), rnd.random() * 360, rnd.uniform(2.5, 3.6)))

def cloud_actor(label, lst):
    a = sma(label, None, fw(0, 0, 0), unreal.Rotator(0.0, 0.0, RYAW), 'EarthSky', [TAG])
    a.static_mesh_component.set_editor_property('visible', False)
    isms = {}
    for n, fx, fy, h, yw, sc in lst:
        nm = 'SM_CloudPuff_%02d' % n
        if nm not in isms:
            ism = add_comp(a, unreal.InstancedStaticMeshComponent, 'ISM_' + nm[3:])
            ism.set_static_mesh(unreal.load_asset(F + nm))
            quiet(ism)
            isms[nm] = ism
        isms[nm].add_instance(unreal.Transform(unreal.Vector(fx * 100, fy * 100, h * 100), unreal.Rotator(0, 0, yw),
                                               unreal.Vector(sc, sc, sc)), False)
    return a, isms

dk, _ = cloud_actor('E5_CloudDeck', deck)
hi, _ = cloud_actor('E5_CloudHigh', high)
log('dome scale %g at %s; deck %d puffs (x %.0f-%.0f, y %.0f-%.0f, base %.0f-%.0f m), high %d (dist %s m)' % (DOME_SCALE, dome.get_actor_location(), len(deck),
    min(d[1] for d in deck), max(d[1] for d in deck), min(d[2] for d in deck), max(d[2] for d in deck),
    min(d[3] for d in deck), max(d[3] for d in deck), len(high), [int(math.hypot(h_[1], h_[2])) for h_ in high]))
# the mains' path on AUTO: how many puff boxes it passes through between the punch and the top (plan-view box, x/y half
# 33/22 m x scale, ignoring yaw; height = mesh height x scale)
hits = set()
for j in range(0, 66):
    x = PUNCH_X + j * (TOP_X - PUNCH_X) / 65.0
    for i_, (n, px_, py_, h, yw, sc) in enumerate(deck):
        r = 22.0 * sc
        if abs(x - px_) < r and abs(RUNWAY_Y - py_) < r and h <= auto_alt(x) <= h + PUFF_H[n] * sc:
            hits.add(i_)
log('AUTO line passes through %d deck puffs between 1,200 and 1,500 m' % len(hits))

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
