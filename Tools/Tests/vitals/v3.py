# Stage 17 V3 PIE helpers: sample the spectating client's view against the watched host's own camera, every frame.
import unreal, math, csv, time, os
import cargo_driver as d
OUT = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals3/data'
os.makedirs(OUT, exist_ok=True)
_s = {}

def _log(m):
    unreal.log('[V3] ' + m)

def sample(tag, secs, who='client', target='server'):
    """Each frame: the watcher's camera (who) and the target's own camera, to <OUT>/<tag>.csv."""
    rows = []; t0 = time.time()
    def tick(dt):
        t = time.time() - t0
        try:
            cw = d.pc(who).player_camera_manager; ct = d.pc(target).player_camera_manager
            a = cw.get_camera_location(); ar = cw.get_camera_rotation(); b = ct.get_camera_location(); br = ct.get_camera_rotation()
            rows.append((t, a.x, a.y, a.z, ar.pitch, ar.yaw, b.x, b.y, b.z, br.pitch, br.yaw))
        except Exception as e:
            rows.append((t,) + (0,) * 10)
        if t > secs:
            unreal.unregister_slate_post_tick_callback(_s[tag])
            with open('%s/%s.csv' % (OUT, tag), 'w', newline='') as f:
                w = csv.writer(f); w.writerow(['t', 'wx', 'wy', 'wz', 'wp', 'wyaw', 'tx', 'ty', 'tz', 'tp', 'tyaw']); w.writerows(rows)
            _log('sample %s done: %d rows' % (tag, len(rows)))
    _s[tag] = unreal.register_slate_post_tick_callback(tick)

def sample_bodies(tag, secs, world='client'):
    """Each frame: every crew character in that machine's world (name, x, y, z), to <OUT>/<tag>.csv (body jitter)."""
    rows = []; t0 = time.time()
    def tick(dt):
        t = time.time() - t0
        try:
            for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc(world), unreal.Character):
                if 'FirstPerson' in c.get_name():
                    l = c.get_actor_location(); rows.append((t, c.get_name(), l.x, l.y, l.z))
        except Exception:
            pass
        if t > secs:
            unreal.unregister_slate_post_tick_callback(_s[tag])
            with open('%s/%s.csv' % (OUT, tag), 'w', newline='') as f:
                w = csv.writer(f); w.writerow(['t', 'name', 'x', 'y', 'z']); w.writerows(rows)
            _log('sample %s done: %d rows' % (tag, len(rows)))
    _s[tag] = unreal.register_slate_post_tick_callback(tick)
