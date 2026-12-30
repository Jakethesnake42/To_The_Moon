"""Pillbox seated-pose probe (editor-operator): bone heights and the knees' distance from the hatch axis, for the gunner
on every machine. pb_pose.bones('tag', 'client') -> '[PB] POSE <tag> <machine> ...'. Hatch axis: world (0, -1900)."""
import math, unreal
import cargo_driver as d, s5_body as s5
BONES = ('head', 'neck_01', 'spine_03', 'pelvis', 'thigh_l', 'calf_l', 'calf_r', 'foot_l', 'foot_r', 'ball_l', 'hand_l', 'hand_r', 'upperarm_l')

def bones(tag, gunner='client', ax=(0.0, -1900.0)):
    for m in sorted(d.pcs()):
        c = s5.body_on(m, s5._name(gunner))
        if not c:
            continue
        mesh = c.get_editor_property('mesh')
        out = []
        for b in BONES:
            p = mesh.get_socket_location(b)
            out.append('%s z%.0f r%.0f' % (b, p.z, math.hypot(p.x - ax[0], p.y - ax[1])))
        unreal.log('[PB] POSE %s %s cap z%.0f | %s' % (tag, m, c.get_actor_location().z, ' | '.join(out)))

def facing(tag, gunner='client'):
    """The direction the knees point (pelvis -> mid-calf, world yaw deg) against the bubble's world yaw, per machine."""
    import pb_pie as pb
    for m in sorted(d.pcs()):
        c = s5.body_on(m, s5._name(gunner))
        mesh = c.get_editor_property('mesh')
        p = mesh.get_socket_location('pelvis'); kl = mesh.get_socket_location('calf_l'); kr = mesh.get_socket_location('calf_r')
        kx, ky = (kl.x + kr.x) / 2 - p.x, (kl.y + kr.y) / 2 - p.y
        t = pb.turret(m)
        by = pb._comp(t, 'BubbleMesh').get_world_rotation().yaw
        unreal.log('[PB] FACE %s %s knees yaw %.1f bubble yaw %.1f diff %.1f' % (tag, m, math.degrees(math.atan2(ky, kx)), by,
                   (math.degrees(math.atan2(ky, kx)) - by + 540) % 360 - 180))

def stand(tag, who):
    """After a drop-out: per machine the capsule half height and radius, crouched, movement mode, and the legs' length
    (pelvis - foot, about 90 standing straight, under 75 bent)."""
    for m in sorted(d.pcs()):
        c = s5.body_on(m, s5._name(who))
        if not c:
            continue
        cap = c.get_component_by_class(unreal.CapsuleComponent)
        mesh = c.get_editor_property('mesh')
        p, f, h = mesh.get_socket_location('pelvis'), mesh.get_socket_location('foot_l'), mesh.get_socket_location('head')
        unreal.log('[PB] STAND %s %s half %.0f r %.0f crouched %s mode %s | cap z%.0f pelvis z%.0f foot z%.0f head z%.0f legs %.0f' % (
            tag, m, cap.get_unscaled_capsule_half_height(), cap.get_unscaled_capsule_radius(), c.get_editor_property('is_crouched'),
            str(c.character_movement.movement_mode).split('.')[-1].split(':')[0], c.get_actor_location().z, p.z, f.z, h.z, p.z - f.z))
