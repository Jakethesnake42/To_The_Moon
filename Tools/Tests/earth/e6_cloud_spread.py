"""Earth launch E6 case G: spread the cloud deck sideways so it reads as a layer from the gate. Rebuilds ONLY the
instances of the open level's E5_CloudDeck (everything else E5_* untouched), with e5_place_sky.py's deck list as updated
for E6: the 110 filler puffs at y +-1,500 m about the runway line (was +-700) and scale 3.0-3.6 (was 1.2-3.6); the 14 on
the AUTO climb line and the 6 at the punch base unchanged. Same random stream (same draws per puff), so E5_CloudHigh
in e5_place_sky.py keeps its positions. Run with bridge_runpy.sh in the editor (not in PIE); APPLY False = dry run."""
import unreal, random

APPLY = globals().get('APPLY', True)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
RUNWAY_Y = -322.5
PUNCH_X, TOP_X, PUNCH_H, TOP_H = 3667.0, 4319.0, 1200.0, 1500.0
PUFF_H = {1: 18.6, 2: 14.8, 3: 22.9, 4: 12.0}
SIDE_M, SC_MIN, SC_MAX = 1500.0, 3.0, 3.6


def log(s):
    out('E6CLOUD ' + s)


def auto_alt(x):
    return PUNCH_H + (x - PUNCH_X) * (TOP_H - PUNCH_H) / (TOP_X - PUNCH_X)


rnd = random.Random(81)
deck = []
for k in range(14):
    n = 1 + len(deck) % 4
    x = PUNCH_X + k * (TOP_X - PUNCH_X) / 13.0
    sc = rnd.uniform(2.4, 3.4)
    deck.append((n, x + rnd.uniform(-15, 15), RUNWAY_Y + rnd.uniform(-25, 25), auto_alt(x) - rnd.uniform(0.3, 0.6) * PUFF_H[n] * sc, rnd.random() * 360, sc))
for k in range(6):
    n = 1 + len(deck) % 4
    sc = rnd.uniform(2.6, 3.6)
    deck.append((n, 3330.0 + k * 140.0 + rnd.uniform(-30, 30), RUNWAY_Y + rnd.uniform(-40, 40), PUNCH_H - rnd.uniform(0.4, 0.7) * PUFF_H[n] * sc, rnd.random() * 360, sc))
while len(deck) < 130:
    n = 1 + len(deck) % 4
    deck.append((n, rnd.uniform(3300.0, 4300.0), RUNWAY_Y + rnd.uniform(-SIDE_M, SIDE_M), rnd.uniform(1200.0, 1600.0) - 0.4 * PUFF_H[n] * 2.4,
                 rnd.random() * 360, rnd.uniform(SC_MIN, SC_MAX)))

acts = [a for a in eas.get_all_level_actors() if a.get_actor_label() == 'E5_CloudDeck']
if len(acts) != 1:
    log('REFUSED: %d E5_CloudDeck actors' % len(acts))
else:
    a = acts[0]
    isms = {c.static_mesh.get_name(): c for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent) if c.static_mesh}
    log('%s: ISMs %s, instances before %d' % (unreal.EditorLevelLibrary.get_editor_world().get_name(), sorted(isms),
                                                sum(c.get_instance_count() for c in isms.values())))
    missing = sorted(set('SM_CloudPuff_%02d' % d_[0] for d_ in deck) - set(isms))
    if missing:
        log('REFUSED: no ISM for %s' % missing)
    elif APPLY:
        a.modify()
        for c in isms.values():
            c.modify()
            c.clear_instances()
        for n, fx, fy, h, yw, sc in deck:
            isms['SM_CloudPuff_%02d' % n].add_instance(unreal.Transform(unreal.Vector(fx * 100, fy * 100, h * 100), unreal.Rotator(0, 0, yw),
                                                                         unreal.Vector(sc, sc, sc)), False)
        log('instances after %d; deck y %.0f..%.0f m, x %.0f..%.0f m, scale %.2f..%.2f' % (
            sum(c.get_instance_count() for c in isms.values()), min(d_[2] for d_ in deck), max(d_[2] for d_ in deck),
            min(d_[1] for d_ in deck), max(d_[1] for d_ in deck), min(d_[5] for d_ in deck), max(d_[5] for d_ in deck)))
    else:
        log('dry run: would place %d puffs, y %.0f..%.0f m' % (len(deck), min(d_[2] for d_ in deck), max(d_[2] for d_ in deck)))
