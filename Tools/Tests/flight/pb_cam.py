"""Pillbox shots from a free viewpoint (editor-operator). Editor Python cannot spawn into a PIE world, so this borrows the
hull camera actor HC_Cam_5_DOCK of that machine's world as the view target (local only, no RPC), moved to the shot and put
back by back(). pb_cam.view('server', (x,y,z), look_at=(x,y,z) or rot=(p,y)); pb_cam.tail('server'); pb_cam.back('server')."""
import unreal
import cargo_driver as d
_saved = {}

def _cam(who, label):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(who), unreal.Actor):
        if a.get_name().startswith(label) or (hasattr(a, 'get_actor_label') and a.get_actor_label() == label):
            return a
    return None

def view(who, loc, look_at=None, rot=None):
    pc = d.pc(who)
    cam = _cam(who, 'HC_Cam_5_DOCK')
    if who not in _saved:
        _saved[who] = (cam, cam.get_actor_location(), cam.get_actor_rotation())
        cam.set_actor_hidden_in_game(True)
    loc = unreal.Vector(*loc)
    r = unreal.MathLibrary.find_look_at_rotation(loc, unreal.Vector(*look_at)) if look_at else unreal.Rotator(roll=0.0, pitch=rot[0], yaw=rot[1])
    cam.set_actor_location_and_rotation(loc, r, False, True)
    pc.set_view_target_with_blend(cam, 0.0)

def tail(who):
    d.pc(who).set_view_target_with_blend(_cam(who, 'HC_Cam_2_TAIL'), 0.0)

def back(who):
    pc = d.pc(who)
    pc.set_view_target_with_blend(pc.get_controlled_pawn(), 0.0)
    if who in _saved:
        cam, l, r = _saved.pop(who)
        cam.set_actor_location_and_rotation(l, r, False, True)
        cam.set_actor_hidden_in_game(False)
