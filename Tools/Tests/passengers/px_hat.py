# Work out the hat's relative transform on the head bone so the hat sits level on the head, front along the body.
HAT_UP = 12.0
HAT_FWD = 1.5
HAT_TILT = 0.0
import cargo_driver as d, px
a = px.pax(d.pc('server'))['P-02']
m = a.get_editor_property('Mesh')
hb = m.get_socket_transform('head', unreal.RelativeTransformSpace.RTS_WORLD)
fwd = a.get_actor_forward_vector()
yaw = a.get_actor_rotation().yaw
up = unreal.Vector(0, 0, 1)
# wanted hat pivot: 12 cm above the head bone along world up, 1.5 cm forward
want_loc = hb.translation + up * HAT_UP + fwd * HAT_FWD
want_rot = unreal.Rotator(roll=0, pitch=HAT_TILT, yaw=yaw)
want = unreal.Transform(want_loc, want_rot, unreal.Vector(1, 1, 1))
rel = want.make_relative(hb)
r = rel.rotation.rotator()
out('head bone world %s rot %s | actor yaw %.1f | hat rel loc %s rot p %.1f y %.1f r %.1f' % (hb.translation, hb.rotation.rotator(), yaw, rel.translation, r.pitch, r.yaw, r.roll))
