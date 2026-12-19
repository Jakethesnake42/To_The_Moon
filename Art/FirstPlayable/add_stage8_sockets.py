"""Adds the passenger stage 8 attach sockets to the passenger mannequin SKM_Manny_Simple (Brief_Stage8_Stowaway.md 4b, 5).

  CoatSocket    on pelvis    SM_Stowaway_CoatSkirt   the coat's waist centre at its belt top
  CoatTopSocket on spine_03  SM_Stowaway_CoatTop     spine_03's own position, upright (the shell is built round it)
  CollarSocket  on neck_01   SM_Stowaway_Collar      the collar's base ring centre (on the coat top's neck ring)
  ShadesSocket  on head      SM_Stowaway_Shades      the frame's back, 1 cm in front of the face
  PassHand      on hand_r    SM_Pax_BoardingPass(_Punched)   the card's Grip in the fingers

The hats need no socket: they stay on BP_PassengerCharacter's HatMesh (attached to `head` with its own transform), and
SM_Pax_Hat_SnapBrim is built with its 12 degree tilt for that same transform.

Each upright socket is defined in the mesh's component space (cm; +Y the mannequin's front, +Z up) and turned so the
socket's +X points forward and +Z up (component yaw 90), the frame the props are built in. The script reads the
reference pose and stores each socket relative to its bone, so the numbers stay right if the skeleton changes.
PassHand is given relative to hand_r directly (bone -X runs to the fingertips): (-14, 2, 0), yaw 180.

The open editor has the mannequin loaded, so run this IN THE EDITOR (editor-operator), then save the mesh there:
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/add_stage8_sockets.py"
Dry run (computes and logs, changes nothing; also safe headless):
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/add_stage8_sockets.py" --dry-run
Re-running updates the sockets in place. Writes Saved/add_stage8_sockets_report.txt.
"""
import os
import sys

import unreal

MESH = '/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'
UPRIGHT = {   # name: (bone, component-space location cm); rotation: +X forward (component +Y), +Z up
    'CoatSocket': ('pelvis', (0.0, 2.5, 104.0)),
    'CoatTopSocket': ('spine_03', (0.0, 4.25, 113.42)),
    'CollarSocket': ('neck_01', (0.0, -0.5, 157.0)),
    'ShadesSocket': ('head', (0.0, 15.0, 166.5)),
}
RELATIVE = {   # name: (bone, relative location cm, relative rotator (pitch, yaw, roll))
    'PassHand': ('hand_r', (-14.0, 2.0, 0.0), (0.0, 180.0, 0.0)),
}
DRY = '--dry-run' in sys.argv
REPORT = os.path.join(unreal.Paths.project_saved_dir(), 'add_stage8_sockets_report.txt')
log = []


def say(msg):
    log.append(msg)
    unreal.log_warning('[stage8_sockets] ' + msg)


sk = unreal.load_asset(MESH)
skel = sk.get_editor_property('skeleton')
pose = unreal.AnimPoseExtensions.get_reference_pose(skel)


def find(name):
    for i in range(sk.num_sockets()):
        s_ = sk.get_socket_by_index(i)
        if str(s_.get_editor_property('socket_name')) == name:
            return s_
    return None


want = {}
up_rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0)          # component space: +X -> +Y (front), +Z up
for name, (bone, loc) in UPRIGHT.items():
    bt = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
    st = unreal.Transform(location=unreal.Vector(*loc), rotation=up_rot, scale=unreal.Vector(1, 1, 1))
    rel = st.make_relative(bt)
    want[name] = (bone, rel.translation, rel.rotation.rotator())
for name, (bone, loc, rot) in RELATIVE.items():
    want[name] = (bone, unreal.Vector(*loc), unreal.Rotator(roll=rot[2], pitch=rot[0], yaw=rot[1]))

changed = False
for name, (bone, loc, rot) in want.items():
    s_ = find(name)
    action = 'update' if s_ else 'add'
    say(f'{name} on {bone}: rel loc ({loc.x:.2f}, {loc.y:.2f}, {loc.z:.2f}) rot (pitch {rot.pitch:.2f}, yaw {rot.yaw:.2f}, '
        f'roll {rot.roll:.2f}) [{action}{" (dry run)" if DRY else ""}]')
    if DRY:
        continue
    # UE 5.8: SocketName and BoneName are read-only to Python, so a new socket is added unnamed, renamed with
    # rename_socket, and parented with set_socket_parent (editor-operator, 19 Dec 2026)
    if s_ is None:
        s_ = unreal.SkeletalMeshSocket(outer=sk)
        sk.add_socket(s_, False)
        sk.rename_socket(s_.get_editor_property('socket_name'), name)
        s_ = find(name)
    s_.set_socket_parent(sk, bone)
    s_.set_editor_property('relative_location', loc)
    s_.set_editor_property('relative_rotation', rot)
    changed = True
if changed:
    sk.modify()
    say('sockets set on SKM_Manny_Simple: save the mesh in the editor (File > Save All, or right-click > Save)')
# check: each socket's component-space location back from the mesh
for name in want:
    s_ = find(name)
    if s_ is None:
        say(f'CHECK {name}: not on the mesh' + (' (dry run)' if DRY else ''))
        continue
    bt = unreal.AnimPoseExtensions.get_bone_pose(pose, str(s_.get_editor_property('bone_name')), unreal.AnimPoseSpaces.WORLD)
    rt = unreal.Transform(location=s_.get_editor_property('relative_location'),
                          rotation=s_.get_editor_property('relative_rotation'), scale=unreal.Vector(1, 1, 1))
    ct = rt.multiply(bt)                                          # relative * bone = component
    fx = ct.transform_direction(unreal.Vector(1, 0, 0))
    fz = ct.transform_direction(unreal.Vector(0, 0, 1))
    say(f'CHECK {name}: component loc ({ct.translation.x:.2f}, {ct.translation.y:.2f}, {ct.translation.z:.2f}) '
        f'+X ({fx.x:.3f}, {fx.y:.3f}, {fx.z:.3f}) +Z ({fz.x:.3f}, {fz.y:.3f}, {fz.z:.3f})')
with open(REPORT, 'w') as f:
    f.write('\n'.join(log) + '\n')
