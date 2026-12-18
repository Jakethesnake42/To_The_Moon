"""Stage 13 retest: move the attraction points (server world only, PIE) onto off-NavMesh spots so the passengers walk to
goals off the NavMesh: the lounge corner (-464,-286), behind the hold luggage rack (67,-766), the photo booth stool
(-955,800). restore() puts them back from the editor level's copies."""
import unreal
import cargo_driver as d
import s13

SPOTS = {'corner': (-464, -286, 35), 'rack': (67, -766, 35), 'stool': (-955, 800, 35)}
PLAN = {'LG_Pt_Telescope_1': 'corner', 'LG_Pt_Telescope_2': 'corner', 'LG_Pt_Telescope_3': 'corner',
        'LG_Pt_Vending_1': 'corner', 'LG_Pt_Vending_2': 'rack', 'LG_Pt_Vending_3': 'rack',
        'LG_Pt_Bench_1a': 'rack', 'LG_Pt_Bench_1b': 'rack', 'LG_Pt_Bench_2a': 'stool', 'LG_Pt_Bench_2b': 'stool',
        'LG_Pt_PhotoBooth_1': 'stool', 'LG_Pt_PhotoBooth_2': 'stool', 'LG_Pt_StaffOnly_1': 'corner',
        'LG_Pt_StaffOnly_2': 'rack'}
_saved = {}


def points(who='server'):
    return {a.get_actor_label(): a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.PassengerAttractionPoint)}


def move():
    pts = points()
    for label, spot in PLAN.items():
        a = pts.get(label)
        if a is None:
            s13.log('OFFMESH no %s' % label); continue
        _saved[label] = a.get_actor_location()
        a.set_actor_location(unreal.Vector(*SPOTS[spot]), False, True)
    s13.log('OFFMESH moved %d points: %s' % (len(_saved), sorted(set(PLAN.values()))))


def restore():
    pts = points()
    for label, loc in _saved.items():
        if label in pts:
            pts[label].set_actor_location(loc, False, True)
    s13.log('OFFMESH restored %d' % len(_saved))
    _saved.clear()
