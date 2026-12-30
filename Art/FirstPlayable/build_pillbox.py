"""Pillbox art (milestone 5, stages P1-P2): the roof Rock-Buster turret. The collar on the hull with the hatch well, the
ceiling trim, the BOOTS placard and the steam vent; the turning bubble (turntable band, glass dome, ribs, ball mounts,
the gunner's seat and footrest, the grip box with the heat dial and the reflector gunsight); the ray-gun barrel; the
heat needle; the SAFE and HOT lamps; the rope ladder (rolled with its pull cord, and down); the zap-ring bolt.
Spec: Docs/Pillbox_Plan.md, Docs/Art/Pillbox_Brief.md.

Not run on its own: build_first_playable.py exec's this file into its own globals after build_ship.py and calls
pillbox_meshes() before its build loop, pillbox_post_build() after it, pillbox_previews() after ship_previews() and
pillbox_renders() at the end. `--only Pillbox` exports this section and renders 34_Pillbox.png.

Frames. The turret frame TF has its origin on the hull crown at HF (1500, 0, 370), +X nose, +Z up. As the rest of the
ship, Blender +Y is PORT (the FBX import flips Y, so the meshes come out as the brief draws them). Pivots:
  SM_Pillbox_Collar         TF origin (static on the hull; replaces SM_ShipExt_PillboxCap and SM_Cabin_CeilingHatch)
  SM_Pillbox_Bubble         TF (0, 0, 12 cm) = the bearing top; yaws about +Z; +X = where the guns point at yaw 0
  SM_Pillbox_Barrel         the trunnion centre (Bubble sockets Barrel_L / Barrel_R); pitches about Y; +X down the barrel
  SM_Pillbox_RopeLadder_*   TF (0, 0, -28 cm) = the ceiling at the hatch centre (HF 342), +Z up, +X nose
"""

PB = {}                                       # preview objects shared by pillbox_previews / pillbox_renders
PB_BUDGET = {'SM_Pillbox_Collar': 1400, 'SM_Pillbox_Bubble': 4200, 'SM_Pillbox_Barrel': 1200,
             'SM_Pillbox_RopeLadder_Down': 1400, 'SM_Pillbox_RopeLadder_Rolled': 600, 'SM_Pillbox_Bolt': 420,
             'SM_Pillbox_BandRepeater': 400}
PB_EYE = Vector((0.0, 0.0, 0.48))             # GunnerEye in the Bubble frame (HF Z 430)
PB_BARREL_Y, PB_BARREL_Z = 0.86, 0.34          # trunnion centres in the Bubble frame (HF Z 416)
PB_DOME_Z, PB_DOME_R = 0.16, 0.66              # dome centre (Bubble frame) and radius: top at HF 464
PB_PLACARD = Vector((0.0421, 0.78, -0.5354))     # the placard plate's centre (TF): abeam the hatch, to port, its top
#   (aft) edge level at HF 320 (the arc's facets sag up to 1.7 cm under the true circle). On the crown line there is no room: the bay's dome lights (r 20 at TF X +-0.72) meet the
#   hatch ring (r 53), and the old spot forward sat over the forward light with the seat's footrest hangers across it
#   from the aisle; the bay ribs are at X +-1.0. Beside the hatch the cabin arc (r 200 round HF Z 150) is lower, so the
#   two rods differ in length (the plate stays level).
PB_PLACARD_TILT = 40.0                           # its face 40 deg from straight down, toward aft (Review 1)
# Review 2: the threat repeater moves off the grip box onto the dome band (SM_Pillbox_BandRepeater). Its face centre in
# the Bubble frame (= SOCKET_ThreatRepeater, Bubble axes) and the face's tilt up toward the eye. 6 cm above the band's
# top rim on a slate post, so the legends stay on screen from -5 to +5 deg of look (on the rim itself they leave the
# bottom of a 16:9, 90 deg view at about +2 deg).
PB_BR_C = Vector((0.56, 0.0, 0.254))
PB_BR_TILT = 25.0
PB_BR_W, PB_BR_H = 0.48, 0.06                  # the strip (producer call: at most 50 wide)
# lens sockets on the strip (u = cm to the gunner's right, v = cm up the face, the turn about the face normal as the
# cockpit bar's TB_SOCK: +X of an arrow = where it points, all four point inward). The sight's struts cross the strip
# at u +-5.9: ROCK ends at -7.25, COLLISION spans +-2.6, HIGH/LOW starts at +10.5.
PB_BR_SOCK = {'Arrow_Left': (-0.21, 0.0, -90), 'Lamp_Rock': (-0.125, 0.0, 0), 'Lamp_Collision': (0.0, -0.0055, 0),
              'Arrow_High': (0.125, 0.0135, 180), 'Arrow_Low': (0.125, -0.0135, 0), 'Arrow_Right': (0.21, 0.0, 90)}
PB_HEAT = lambda h: 210.0 - 240.0 * h         # heat 0..1 -> dial angle (deg, dial frame: x right, y up)


def _pb_wrap_text(a, s, cap, sw, r, z, ang, out=True):
    """Text wrapped round a vertical cylinder of radius r, centred on azimuth ang (deg), cap line at height z,
    readable from outside (out=True) or from the axis."""
    b = bm_text(s, cap, None, 1)
    for v in b.verts:
        g = math.radians(ang) + (v.co.x / r if out else -v.co.x / r)
        v.co = Vector((r * math.cos(g), r * math.sin(g), z + v.co.y))
    orient(b, lambda c: Vector((c.x, c.y, 0)) * (1 if out else -1))
    a.add(b, sw, mat=Matrix.Identity(4))


def _pb_collar():
    a = Asset('SM_Pillbox_Collar', 'Pillbox collar (P1): the fixed ring on the hull crown that the bubble turns on. Hull Cream skirt r 94 from 22 below the crown (it sinks into the hull\'s curve) to a slate top annulus r 56-80 at +8, a chrome bearing race r 80-86 (+8 to +12) with 16 chrome bolt heads on the skirt; the hatch well r 45 (Panel Slate, faces the axis) from the ceiling (-28, HF 342) up to +8; in the cabin a chrome ceiling ring r 45-53 with a lip, a Hull Cream placard MIND THE GUNNER\'S BOOTS forward of it and a slate louvred steam vent aft of it. Replaces SM_ShipExt_PillboxCap (outside) and SM_Cabin_CeilingHatch (inside) when the upgrade is owned. Pivot: TF origin, HF (1500, 0, 370) on the crown, +Z up, +X nose. Sockets Bubble (+12, the bearing top), SteamVent (+X down into the cabin), LadderTop (the ceiling at the hatch centre). UCX: one 16-sided hull of the skirt.')
    a.add(lathe_wind([(0.94, -0.22), (0.94, -0.02), (0.88, 0.06), (0.80, 0.08)], 24), 'HullCream', smooth_angle=30)
    a.add(lathe_wind([(0.80, 0.08), (0.56, 0.08)], 24), 'PanelSlate')
    a.add(lathe_wind([(0.86, 0.075), (0.86, 0.11), (0.83, 0.12), (0.80, 0.12), (0.80, 0.08)], 24), 'ChromeTrim', smooth_angle=50)
    a.add(lathe_wind([(0.56, 0.08), (0.45, 0.08), (0.45, -0.28)], 20), 'PanelSlate')
    for k in range(16):
        g = 2 * math.pi * (k + 0.5) / 16
        a.add(rivet(0.016, 4), 'ChromeTrim', mat=T(0.91 * math.cos(g), 0.91 * math.sin(g), 0.02) @ R(0, 0, 0) @ m_tilt(g, 35))
    # cabin side: the ceiling ring and lip (faces the axis, then down, then out)
    a.add(lathe_wind([(0.45, -0.265), (0.45, -0.29), (0.53, -0.29), (0.53, -0.265)], 20), 'ChromeTrim', smooth_angle=50)
    # the placard (Review 1): a Hull Cream plate 40 x 11 x 0.6 hung from the cabin ceiling on two chrome rods r 0.4,
    # beside the hatch (PB_PLACARD), its face tilted 40 deg toward aft so it reads from the aisle at a normal glance
    # up. Top (aft) edge HF 320, bottom (forward) edge HF 313. Frame: x = the reader's right (-Y), y = up the plate
    # (aft and up), z = out of the face (aft and down).
    PL_T, PL_C = math.radians(PB_PLACARD_TILT), PB_PLACARD
    u_ = Vector((-math.cos(PL_T), 0, math.sin(PL_T)))
    n_ = Vector((-math.sin(PL_T), 0, -math.cos(PL_T)))
    CF = Matrix(((0, u_.x, n_.x, PL_C.x), (-1, u_.y, n_.y, PL_C.y), (0, u_.z, n_.z, PL_C.z), (0, 0, 0, 1)))
    a.add(bm_extrude(rrect(0.40, 0.11, 0.01, 2), -0.006, 0.0), 'HullCream', mat=CF)
    text(a, "MIND THE GUNNER'S BOOTS", 0.030, 'Ink', CF, 0, 0.014, 0.001, max_w=0.37, res=1)
    text(a, 'GOPHER SPACELINES THANKS YOU', 0.012, 'Ink', CF, 0, -0.032, 0.001, max_w=0.37, res=1)
    top_ = PL_C + u_ * 0.055 - n_ * 0.003                           # the top edge's centre, mid-thickness
    for sy in (-1, 1):
        ry = PL_C.y + sy * 0.15
        ceil_z = 1.50 + math.sqrt(2.00 ** 2 - ry * ry) - 3.70 + 0.005      # the cabin arc (HF) in TF, 5 mm into it
        cord(a, [(top_.x, ry, ceil_z), (top_.x, ry, top_.z)], 0.004, 'ChromeTrim', 6)
    VF = T(-0.70, 0, -0.205) @ R(180, 0, 0)                       # steam vent
    a.add(bm_box(0.12, 0.26, 0.03, 0.005, 1), 'PanelSlate', mat=VF @ T(0, 0, 0.015))
    for k in range(5):
        a.add(bm_box(0.012, 0.22, 0.006), 'Ink', mat=VF @ T(-0.04 + 0.02 * k, 0, 0.031))
    a.socket('Bubble', (0, 0, 0.12))
    a.socket('SteamVent', mat=m_on((-0.70, 0, -0.24), (0, 0, -1), (1, 0, 0)))
    a.socket('LadderTop', (0, 0, -0.28))
    a.col_hull([(0.94 * math.cos(2 * math.pi * k / 16), 0.94 * math.sin(2 * math.pi * k / 16), z_)
                for k in range(16) for z_ in (-0.22, 0.12)])


def m_tilt(g, deg):
    """Tilt a +Z-up part outward by deg at azimuth g (radians): rivets on the skirt slope."""
    return Matrix.Rotation(math.radians(deg), 4, Vector((-math.sin(g), math.cos(g), 0)))


def _pb_glass_strip(a, r, az0, az1, el0, el1, n=6):
    """A cartoon glint strip on the dome (slot 1, vertex alpha 1): a band of the sphere a hair outside it."""
    f0 = len(a.bm.faces)
    rows = []
    for el in (el0, el1):
        e = math.radians(el)
        rows.append([Vector((r * math.cos(e) * math.cos(math.radians(az)), r * math.cos(e) * math.sin(math.radians(az)),
                             PB_DOME_Z + r * math.sin(e))) for az in [az0 + (az1 - az0) * k / n for k in range(n + 1)]])
    b = orient(bm_tris(qstrip(rows)), lambda c: c - Vector((0, 0, PB_DOME_Z)))
    a.add(b, None, mat=Matrix.Identity(4), mat_index=1)
    glint_mark(a, f0)


def _pb_bubble():
    a = Asset('SM_Pillbox_Bubble', 'Pillbox bubble (P1): everything that turns with the gunner. A Shuttle Orange turntable band r 78 x 14 with ROCK-BUSTER (Hull Cream, cap 7) at the front and AIM AWAY FROM FACE (Ink on a cream sticker) at the back, chrome top rim r 66-78; a glass hemisphere r 66 on MATERIAL SLOT 1 (M_Windshield_Glass, both faces, two glint strips upper port and one low on the starboard side) with four chrome ribs at 50/130/230/310 deg (the front and sides stay clear) and a chrome finial; two Shuttle Orange ball mounts r 13 on slate struts at Y +-86, Z 34 (the barrels pitch in them); inside: a Cabin Teal tractor seat (pan HF 350, at the bottom of the hatch well, so the gunner\'s legs hang into the cabin), slate hangers to the band, a footrest bar at HF 290 on two chrome rods; a slate grip box on an arm in front of the chest with two Hi-Vis grips (Ink thumb triggers), the heat dial (Hull Cream face, Go Green 0-60 %, Shuttle Orange 60-85, Hazard Red 85-100 bands, Ink ticks) and a reflector gunsight (chrome ring r 6 x 0.25 on two side struts, glass on slot 1, a Starlight glow ring-and-dot reticle) on the eye line. Pivot: the bearing top, TF (0, 0, 12) = HF (1500, 0, 382); yaws about +Z; +X = the guns\' forward. Sockets Barrel_L, Barrel_R (+X forward), GunnerEye (HF Z 430), SeatPose (pelvis), HeatNeedle (+Z out of the dial), Lamp_Safe, Lamp_Hot (+Z out), ThreatRepeater (the band repeater\'s face centre, Bubble axes). UCX: one hull of the band and dome (the seat and footrest below the ceiling have none).')
    a.mats = [MAT, MAT_GLASS]
    # turntable band
    a.add(lathe_wind([(0.78, -0.005), (0.78, 0.14)], 32), 'ShuttleOrange', smooth_angle=50)
    a.add(lathe_wind([(0.80, -0.02), (0.80, 0.0), (0.78, 0.0)], 32), 'ChromeTrim', smooth_angle=50)
    a.add(lathe_wind([(0.78, 0.14), (0.75, 0.16), (0.66, 0.16)], 32), 'ChromeTrim', smooth_angle=50)
    _pb_wrap_text(a, 'ROCK-BUSTER', 0.07, 'HullCream', 0.782, 0.07, 0.0)
    SF = Matrix.Rotation(math.radians(180), 4, 'Z')
    st = [Vector((0.783 * math.cos(math.radians(180 + d)), 0.783 * math.sin(math.radians(180 + d)), z_))
          for d in (-12, 12) for z_ in (0.03, 0.11)]
    sticker = [[st[0], st[2], st[3], st[1]]]
    a.add(orient(bm_tris(sticker), lambda c: Vector((c.x, c.y, 0))), 'HullCream', mat=Matrix.Identity(4))
    _pb_wrap_text(a, 'AIM AWAY', 0.022, 'Ink', 0.786, 0.08, 180.0)
    _pb_wrap_text(a, 'FROM FACE', 0.022, 'Ink', 0.786, 0.045, 180.0)
    # glass dome (both faces) and glints
    for flip in (False, True):
        g = hemi(PB_DOME_R, 20, 10, True)
        if flip:
            bmesh.ops.reverse_faces(g, faces=g.faces)
        a.add(g, None, mat=T(0, 0, PB_DOME_Z), mat_index=1)
    # Review 2 section 4: both strips half as wide again (about their middle) and a third low on the starboard side
    # (between the ribs at 230 and 310), so the dome's curve shows from every side
    _pb_glass_strip(a, PB_DOME_R + 0.003, 105, 150, 33.5, 42.5)
    _pb_glass_strip(a, PB_DOME_R + 0.003, 112, 140, 45.25, 49.75)
    _pb_glass_strip(a, PB_DOME_R + 0.003, 242, 292, 14, 22)
    for az in (50, 130, 230, 310):
        pts = [(0.672 * math.cos(math.radians(e)) * math.cos(math.radians(az)),
                0.672 * math.cos(math.radians(e)) * math.sin(math.radians(az)),
                PB_DOME_Z + 0.672 * math.sin(math.radians(e))) for e in range(0, 91, 15)]
        cord(a, pts, 0.012, 'ChromeTrim', 6)
    a.add(lathe_wind([(0.09, PB_DOME_Z + 0.655), (0.08, PB_DOME_Z + 0.675), (0.0, PB_DOME_Z + 0.685)], 12), 'ChromeTrim', smooth_angle=60)
    a.add(bm_cyl(0.008, 0.08, 6), 'ChromeTrim', (0, 0, PB_DOME_Z + 0.72))
    a.add(bm_sphere(0.025, 10, 6), 'ChromeTrim', (0, 0, PB_DOME_Z + 0.77))
    # ball mounts on struts
    for sd in (1, -1):
        y = sd * PB_BARREL_Y
        a.add(bm_sphere(0.13, 12, 8), 'ShuttleOrange', (0, y, PB_BARREL_Z))
        a.add(bm_outward(bm_lathe_open([(0.133, -0.018), (0.133, 0.018)], 12)), 'ChromeTrim', mat=T(0, y, PB_BARREL_Z) @ R(90, 0, 0))
        a.add(lathe_wind([(0.06, 0.0), (0.06, 0.012), (0.0, 0.016)], 12), 'ChromeTrim', mat=T(0, y + sd * 0.128, PB_BARREL_Z) @ R(-90 * sd, 0, 0))
        beam(a, (0.10, sd * 0.74, 0.12), (0.04, y - sd * 0.06, PB_BARREL_Z - 0.06), 0.08, 0.05, 'PanelSlate', 0.01)
        beam(a, (-0.10, sd * 0.74, 0.12), (-0.04, y - sd * 0.06, PB_BARREL_Z - 0.06), 0.08, 0.05, 'PanelSlate', 0.01)
        a.socket('Barrel_' + ('L' if sd > 0 else 'R'), (0, y, PB_BARREL_Z))
    # the seat (pan at HF 350 = -0.32 here), hangers to the band, footrest at HF 290
    a.add(bm_box(0.36, 0.40, 0.06, 0.02, 2), 'CabinTeal', (0.0, 0, -0.35))
    a.add(bm_box(0.06, 0.40, 0.44, 0.02, 2), 'CabinTeal', mat=T(-0.21, 0, -0.10) @ R(0, -10, 0))
    a.add(bm_box(0.04, 0.30, 0.04, 0.01, 1), 'PanelSlate', (-0.02, 0, -0.395))
    for sy in (-1, 1):
        beam(a, (-0.25, sy * 0.17, 0.10), (-0.66, sy * 0.17, 0.14), 0.04, 0.03, 'PanelSlate')
        beam(a, (-0.25, sy * 0.17, 0.10), (-0.22, sy * 0.17, -0.36), 0.04, 0.03, 'PanelSlate')
        cord(a, [(0.15, sy * 0.15, -0.38), (0.24, sy * 0.15, -0.92)], 0.010, 'ChromeTrim', 6)
    a.add(bm_box(0.05, 0.38, 0.025, 0.008, 1), 'PanelSlate', (0.24, 0, -0.925))
    # grip box on an arm from the front of the band
    beam(a, (0.70, 0, 0.13), (0.40, 0, 0.17), 0.06, 0.04, 'PanelSlate', 0.01)
    GB = T(0.36, 0, 0.19) @ R(0, 25, 0)                 # top face tilted toward the gunner
    a.add(bm_box(0.12, 0.30, 0.13, 0.015, 2), 'PanelSlate', mat=GB)
    for sy in (-1, 1):
        a.add(bm_box(0.05, 0.05, 0.03, 0.008, 1), 'PanelSlate', mat=GB @ T(0, sy * 0.165, 0.0))
        a.add(bm_cyl(0.022, 0.13, 10, bev=0.008), 'HiVisYellow', mat=GB @ T(0, sy * 0.195, 0.05))
        a.add(bm_box(0.02, 0.02, 0.012, 0.004, 1), 'Ink', mat=GB @ T(-0.012, sy * 0.195, 0.12))
    DF = GB @ T(0, 0, 0.066)                            # dial frame on the top face: x right (toward -Y), y up (toward -X)
    DF = DF @ R(0, 0, 90)
    a.add(lathe_wind([(0.058, 0.0), (0.058, 0.008), (0.050, 0.010)], 20), 'ChromeTrim', mat=DF, smooth_angle=50)
    a.add(bm_disc(0.050, 20), 'HullCream', mat=DF @ T(0, 0, 0.004))
    for h0, h1, sw in ((0.0, 0.60, 'GoGreen'), (0.60, 0.85, 'ShuttleOrange'), (0.85, 1.0, 'HazardRed')):
        a.add(bm_flat_polys([flat_sector(0.034, 0.045, PB_HEAT(h1), PB_HEAT(h0), 8)]), sw, mat=DF @ T(0, 0, 0.0045))
    for k in range(5):
        g = math.radians(PB_HEAT(k / 4))
        a.add(bm_flat_polys([poly_beam((0.030 * math.cos(g), 0.030 * math.sin(g)), (0.046 * math.cos(g), 0.046 * math.sin(g)), 0.003)]),
              'Ink', mat=DF @ T(0, 0, 0.005))
    text(a, 'HEAT', 0.008, 'Ink', DF, 0, -0.022, 0.005, res=1)
    a.socket('HeatNeedle', mat=DF @ T(0, 0, 0.006))
    a.socket('Lamp_Safe', mat=GB @ T(0, 0.10, 0.066))
    a.socket('Lamp_Hot', mat=GB @ T(0, -0.10, 0.066))
    for sy in (-1, 1):                                  # lamp bezels
        a.add(lathe_wind([(0.022, 0.0), (0.022, 0.006), (0.018, 0.007)], 12), 'ChromeTrim', mat=GB @ T(0, sy * 0.10, 0.065), smooth_angle=50)
    # the threat repeater (Review 2): SM_Pillbox_BandRepeater on the band, its face centre here (Bubble axes); the grip
    # box keeps the grips, the dial and the two lamps
    a.socket('ThreatRepeater', PB_BR_C)
    # reflector gunsight on the eye line (Review 1 must-fix: thin ring r 6 x 0.25, no centre post, two side struts r 0.3
    # from the grip arm to the ring's 4:30 and 7:30 points, reticle circle r 2.2 and dashes 2.9-4.3; opaque chrome;
    # the sight glass on slot 1 has no glint strips). The ring stays centred on the eye line: its centre is the aim point.
    SG_X, SG_R = 0.40, 0.06
    k45 = SG_R * math.sqrt(0.5)                         # 4.24 cm: the 4:30 / 7:30 points
    for sy in (-1, 1):
        # r 0.25, not the review's 0.3: 0.3 projects to about 10 px at 1280 and hides 59 % of a 20 px rock centred on it;
        # 0.25 (8 px, the ring tube's width) keeps every 20 px disc at least half visible (PILLBOX SIGHT check)
        cord(a, [(SG_X, sy * k45, 0.25), (SG_X, sy * k45, PB_EYE.z - k45)], 0.0025, 'ChromeTrim', 6)
    SG = T(SG_X, 0, PB_EYE.z) @ R(0, 90, 0)            # +Z toward the nose: the sight's axis
    a.add(bm_torus(SG_R, 0.0025, 24, 4), 'ChromeTrim', mat=SG)
    for flip in (0, 180):
        a.add(bm_disc(SG_R - 0.002, 16), None, mat=SG @ R(flip, 0, 0), mat_index=1)
    ret = stroke(arc_pts(0, 0, 0.022, 0, 360, 16)[:-1], 0.0018, closed=True) + [arc_pts(0, 0, 0.0025, 0, 360, 8)[:-1]]
    for k in range(4):
        g = math.radians(90 * k)
        ret.append(poly_beam((0.029 * math.cos(g), 0.029 * math.sin(g)), (0.043 * math.cos(g), 0.043 * math.sin(g)), 0.0018))
    a.add(bm_flat_tri([p for p in ret if len(p) >= 3]), 'Starlight_Glow', mat=SG @ R(180, 0, 0) @ T(0, 0, 0.0008))
    a.socket('GunnerEye', mat=T(*PB_EYE))
    a.socket('SeatPose', (-0.02, 0, -0.30))
    pts = [(0.80 * math.cos(2 * math.pi * k / 16), 0.80 * math.sin(2 * math.pi * k / 16), z_) for k in range(16) for z_ in (-0.02, 0.16)]
    pts += [(0.45 * math.cos(2 * math.pi * k / 8), 0.45 * math.sin(2 * math.pi * k / 8), PB_DOME_Z + 0.47) for k in range(8)]
    pts += [(0, 0, PB_DOME_Z + 0.68)]
    a.col_hull(pts)


def _pb_barrel():
    a = Asset('SM_Pillbox_Barrel', 'Pillbox ray-gun barrel (P1, one mesh used twice): a chrome rear ball r 7, a Shuttle Orange body r 8.5 (x -16 to 20) with an Ink band, four chrome cooling fins r 13 on a slate core (x 22 to 44), a chrome barrel r 3.5 to x 95, three chrome emitter rings stepping down (r 8.5 / 6.5 / 4.5 at x 80 / 87 / 93) on thin spokes and a chrome tip ball r 3. 60s ray gun, read from the cabin portholes and the rails. Pivot: the trunnion centre (the Bubble\'s Barrel_L / Barrel_R socket); pitches about Y, +X down the barrel, +Z up. Socket Muzzle (x 100, +X out). UCX: one box round the body and fins.')
    a.add(bm_sphere(0.07, 10, 6), 'ChromeTrim', (-0.16, 0, 0))
    a.add(bm_cyl(0.085, 0.36, 12, bev=0.012), 'ShuttleOrange', mat=along_x(-0.16, 0.20))
    a.add(bm_outward(bm_lathe_open([(0.0865, -0.015), (0.0865, 0.015)], 12)), 'Ink', mat=along_x(0.05, 0.05) @ T(0, 0, 0))
    a.add(bm_cyl(0.06, 0.26, 12), 'PanelSlate', mat=along_x(0.20, 0.46))
    for x in (0.25, 0.30, 0.35, 0.40):
        a.add(bm_cyl(0.13, 0.012, 12), 'ChromeTrim', mat=along_x(x - 0.006, x + 0.006))
    a.add(bm_cyl(0.035, 0.52, 10), 'ChromeTrim', mat=along_x(0.44, 0.96))
    for x, r_ in ((0.80, 0.085), (0.87, 0.065), (0.93, 0.045)):
        a.add(bm_torus(r_, 0.011, 12, 4), 'ChromeTrim', mat=T(x, 0, 0) @ R(0, 90, 0))
        for k in range(3):
            g = math.radians(90 + 120 * k)
            cord(a, [(x, 0.03 * math.cos(g), 0.03 * math.sin(g)), (x, (r_ - 0.008) * math.cos(g), (r_ - 0.008) * math.sin(g))], 0.004, 'ChromeTrim', 4)
    a.add(bm_sphere(0.03, 10, 6), 'ChromeTrim', (0.97, 0, 0))
    a.socket('Muzzle', (1.00, 0, 0))
    a.col((0.66, 0.26, 0.26), (0.14, 0, 0))


def _pb_small_parts():
    n = Asset('SM_Pillbox_HeatNeedle', 'Heat dial needle (P2): an Ink tapered needle 4.2 long with a chrome hub r 0.8. Pivot: the hub (the Bubble\'s HeatNeedle socket), +Z out of the dial, the needle along +X; code turns it about Z to 210 - 240 x heat degrees (0 lower left, 1 lower right). No collision.', nocol=True)
    n.add(bm_flat_polys([[(-0.008, -0.002), (0.042, -0.0006), (0.042, 0.0006), (-0.008, 0.002)]]), 'Ink', mat=T(0, 0, 0.001))
    n.add(lathe_wind([(0.008, 0.0), (0.008, 0.002), (0.0, 0.004)], 10), 'ChromeTrim', smooth_angle=60)
    for st, sw in (('Off', 'PanelSlate'), ('On', 'GoGreen_Lamp')):
        l = Asset(f'SM_Pillbox_Lamp_Safe_{st}', f'SAFE lamp (P2), {"lit: Go Green lamp on MI_Palette_Lamp, steady while the gun is locked out of flight (docked, boarding)" if st == "On" else "off: Panel Slate"}: a round lens r 1.8 with an Ink check mark. Pivot at the Bubble\'s Lamp_Safe socket, +Z out. No collision.', nocol=True)
        l.add(lathe_wind([(0.018, 0.0), (0.016, 0.006), (0.0, 0.008)], 12), sw, smooth_angle=60)
        l.add(bm_flat_polys(stroke([(-0.008, 0.0), (-0.002, -0.006), (0.009, 0.006)], 0.0025)), 'Ink', mat=T(0, 0, 0.0085))
    for st, sw in (('Off', 'Ink'), ('On', 'HazardRed_Glow')):
        l = Asset(f'SM_Pillbox_Lamp_Hot_{st}', f'HOT lamp (P2), {"lit: Hazard Red glow on MI_Palette_Lamp, blinking 2 Hz while overheated" if st == "On" else "off: Ink (a dead bulb; it blinks)"}: a triangular lens side 3.6 with an Ink ! legend. Pivot at the Bubble\'s Lamp_Hot socket, +Z out. No collision.', nocol=True)
        tri = [(0.0, 0.020), (-0.018, -0.011), (0.018, -0.011)]
        l.add(bm_extrude(tri, 0.0, 0.007, 0.002), sw)
        if st == 'On':
            l.add(bm_flat_polys([rect(-0.0015, -0.002, 0.0015, 0.010), rect(-0.0015, -0.007, 0.0015, -0.004)]), 'Ink', mat=T(0, 0, 0.0072))
        else:
            l.add(bm_flat_polys([rect(-0.0015, -0.002, 0.0015, 0.010), rect(-0.0015, -0.007, 0.0015, -0.004)]), 'PanelSlate', mat=T(0, 0, 0.0072))
    b = Asset('SM_Pillbox_Bolt', 'Zap-ring bolt (P2, cosmetic): a Starlight glow ring r 30 x 3.5 with two smaller echo rings (r 22 at -50, r 14 at -100) and a thin core streak r 2 from -100 to 0, all Starlight_Glow on MI_Palette_Lamp. Flies along +X at 600 m/s in the ship frame; Niagara or a pooled mesh. Pivot: the lead ring\'s centre, +X = travel. No collision.', nocol=True)
    for x, r_, t in ((0.0, 0.30, 0.035), (-0.5, 0.22, 0.026), (-1.0, 0.14, 0.018)):
        b.add(bm_torus(r_, t, 16, 4), 'Starlight_Glow', mat=T(x, 0, 0) @ R(0, 90, 0))
    b.add(bm_cyl(0.02, 1.0, 6), 'Starlight_Glow', mat=along_x(-1.0, 0.0))


def _pb_ladder():
    # rolled: a bundle at the hatch's aft edge, the pull cord with a Hi-Vis handle and a tag
    r = Asset('SM_Pillbox_RopeLadder_Rolled', 'Rope ladder, rolled (P1; shown while nobody is on the gun): a walnut-and-rope bundle r 9 x 48 across the aisle at the hatch\'s aft edge (TF X -36), two Ink tie straps, two chrome hooks on the ceiling ring; a rope pull cord hanging to HF 187 with a Hi-Vis T handle (the Use target) and a Hull Cream tag PULL / ROCK-BUSTER. Pivot: TF (0, 0, -28) (the ceiling at the hatch centre, HF 342), +Z up, +X nose. Socket Use (the handle, +X toward the nose). No collision (the aisle stays clear).', nocol=True)
    r.add(bm_cyl(0.09, 0.48, 12), 'StationPanel', mat=T(-0.36, 0, -0.10) @ R(90, 0, 0))
    for sy in (-1, 1):
        r.add(bm_cyl(0.075, 0.02, 12), 'WalnutVeneer', mat=T(-0.36, sy * 0.245, -0.10) @ R(90, 0, 0))
        r.add(bm_outward(bm_lathe_open([(0.093, -0.012), (0.093, 0.012)], 12)), 'Ink', mat=T(-0.36, sy * 0.14, -0.10) @ R(90, 0, 0))
        cord(r, [(-0.40, sy * 0.20, 0.0), (-0.40, sy * 0.20, -0.04), (-0.37, sy * 0.20, -0.02)], 0.008, 'ChromeTrim', 6)
    cord(r, [(-0.30, 0, -0.17), (-0.30, 0, -1.52)], 0.007, 'StationPanel', 6)
    r.add(bm_cyl(0.022, 0.16, 10, bev=0.008), 'HiVisYellow', mat=T(-0.30, 0, -1.55) @ R(90, 0, 0))
    tag = Matrix(((0, 0, -1, 0), (-1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))   # face frame: x = -Y (reader's right seen from aft), y = +Z, z = -X
    TG = T(-0.303, 0, -1.40) @ tag
    r.add(bm_flat_polys([rrect(0.10, 0.06, 0.006, 2)]), 'HullCream', mat=TG)
    text(r, 'PULL', 0.018, 'Ink', TG, 0, 0.010, 0.0008, res=1)
    text(r, 'ROCK-BUSTER', 0.009, 'Ink', TG, 0, -0.014, 0.0008, max_w=0.09, res=1)
    TB = TG @ R(0, 180, 0)
    r.add(bm_flat_polys([rrect(0.10, 0.06, 0.006, 2)]), 'HullCream', mat=TB @ T(0, 0, 0.0002))
    text(r, 'PULL', 0.018, 'Ink', TB, 0, 0.010, 0.001, res=1)
    r.socket('Use', mat=m_on((-0.30, 0, -1.55), (1, 0, 0), (0, 0, 1)))
    # down: two rope stiles from the hooks to the floor (HF 0 = -3.42 here), walnut rungs every 30, the foot curls aft
    d = Asset('SM_Pillbox_RopeLadder_Down', 'Rope ladder, down (P1; shown while the gun is manned and for 2 s after): two rope stiles r 1.2 from the chrome hooks at the hatch\'s aft edge (TF X -40, Y +-20) to the cabin floor, eleven walnut rungs r 1.8 x 44 every 30 with rope knots, the last 30 curling aft along the floor; a slight belly forward so it reads as rope. Pivot: TF (0, 0, -28) (HF 342), +Z up, +X nose. No collision (people and the trolley push through it; Could: a cable sim).', nocol=True)
    for sy in (-1, 1):
        cord(d, [(-0.40, sy * 0.20, 0.0), (-0.40, sy * 0.20, -0.04), (-0.37, sy * 0.20, -0.02)], 0.008, 'ChromeTrim', 6)
    zs = [-0.06 - 0.30 * k for k in range(12)]
    bow = lambda z: -0.40 + 0.05 * math.sin(math.pi * min(1.0, (-z) / 3.30))
    for sy in (-1, 1):
        pts = [(bow(z), sy * 0.20, z) for z in [0.0] + zs[:-1] + [-3.30]]
        pts += [(-0.46, sy * 0.20, -3.40), (-0.70, sy * 0.20, -3.41)]
        cord(d, pts, 0.012, 'StationPanel', 6)
    for z in zs[1:-1]:
        x = bow(z)
        d.add(bm_cyl(0.018, 0.44, 8), 'WalnutVeneer', mat=T(x, 0, z) @ R(90, 0, 0))
        for sy in (-1, 1):
            d.add(bm_cyl(0.021, 0.035, 6), 'StationPanel', (x, sy * 0.20, z))
    d.add(bm_cyl(0.018, 0.44, 8), 'WalnutVeneer', mat=T(-0.60, 0, -3.40) @ R(90, 0, 0))


def _pb_band_repeater():
    """Review 2 section 1 and the producer call: the gunner's threat repeater on the dome band, all six cockpit signals."""
    t = math.radians(PB_BR_TILT)
    # strip frame SF (pivot = the face centre): x = the gunner's right (-Y), y = up the face, z = out toward the eye
    SF = Matrix(((0, math.sin(t), -math.cos(t), 0), (-1, 0, 0, 0), (0, math.cos(t), math.sin(t), 0), (0, 0, 0, 1)))
    LF = SF @ R(0, 0, 90)                               # lens frame (the cockpit's): +X up the face, +Y the gunner's left
    a = Asset('SM_Pillbox_BandRepeater', f'Pillbox threat repeater (Review 2): a Panel Slate strip {PB_BR_W * 100:.0f} x {PB_BR_H * 100:.0f} x 1.5 with a chrome edge, its face tilted {PB_BR_TILT:.0f} deg up toward the gunner, on a slate post on the grip arm just inside the dome band\'s top rim (face centre 56 ahead of the bearing and 23 under the eye, about 62 from it). Lens sockets as the cockpit SM_FlightDeck_ThreatBar\'s (+Z out of the face; +X up for the lamps, the pointing direction for the arrows; u = cm to the gunner\'s right): Arrow_Left (u -21, points right), Lamp_Rock (u -12.5), Lamp_Collision (u 0, v -0.55), Arrow_High (u +12.5, v +1.35, points down), Arrow_Low (u +12.5, v -1.35, points up), Arrow_Right (u +21, points left). They take SM_Pillbox_RockLamp_*, SM_Pillbox_CollisionLamp_*, SM_Pillbox_ThreatArrow_* at scale 1. Pivot = the face centre (Bubble SOCKET_ThreatRepeater), Bubble axes. No collision.', nocol=True)
    a.add(bm_extrude(rrect(PB_BR_W, PB_BR_H, 0.008, 2), -0.015, 0.0), 'PanelSlate', mat=SF)
    _o = rrect(PB_BR_W + 0.004, PB_BR_H + 0.004, 0.009, 2)
    _i = rrect(PB_BR_W - 0.006, PB_BR_H - 0.006, 0.006, 2)
    a.add(bm_band(_o + _o[:1], _i + _i[:1], 0.0, 0.003), 'ChromeTrim', mat=SF)
    # the post: from the grip arm's top (Bubble Z 0.16) up into the strip's back
    a.add(bm_box(0.03, 0.04, 0.072, 0.005, 1), 'PanelSlate', (0.014, 0, 0.196 - PB_BR_C.z))   # behind the face, 4 wide
    for sn, (u, v, rz) in PB_BR_SOCK.items():
        a.socket(sn, mat=LF @ T(v, -u, 0.0) @ R(0, 0, rz))
    # the lenses (pivot = the seat centre on the strip face, +Z out, +X up), the cockpit's three shapes at cap 3.0:
    # lit Hazard Red glow (MI_Palette_Lamp) with Ink legends, off Ink (a dead bulb) with Regolith legends; the arrows
    # are legends themselves: off Regolith, lit Hazard Red
    rock = rrect(0.105, 0.046, 0.008, 2)
    tri = rtri(0.052, 0.004, 3)
    arrow = [(0.012, 0.0), (-0.012, 0.020), (-0.0055, 0.0), (-0.012, -0.020)]       # 4.0 W x 2.4 L, notched, points +X
    for st in ('Off', 'On'):
        on = st == 'On'
        body, legend = ('HazardRed_Glow', 'Ink') if on else ('Ink', 'Regolith')
        l = Asset('SM_Pillbox_RockLamp_' + st, f'Band repeater ROCK lens, {"lit: Hazard Red glow with an Ink legend (MI_Palette_Lamp), steady" if on else "off: Ink with a Regolith legend"}. Rounded rectangle 10.5 W x 4.6 H, 1.2 thick (0.9 sunk, 0.3 proud), ROCK cap 3.0. Pivot = SM_Pillbox_BandRepeater SOCKET_Lamp_Rock, +Z out, +X up. No collision.', nocol=True)
        l.add(bm_extrude(rock, -0.009, 0.003, cham=0.003, back=False), body, mat=HB_F)
        text(l, 'ROCK', 0.03, legend, HB_F, 0, 0, 0.0035, max_w=0.092, res=1)
        l = Asset('SM_Pillbox_CollisionLamp_' + st, f'Band repeater COLLISION lens, {"lit: Hazard Red glow with an Ink ! (MI_Palette_Lamp), blinks 1 Hz" if on else "off: Ink with a Regolith !"}. Rounded triangle side 5.2 pointing up the face, 1.2 thick, ! cap 2.4, 2 mm proud. Pivot = SOCKET_Lamp_Collision, +Z out, +X up. No collision.', nocol=True)
        l.add(bm_extrude(tri, -0.009, 0.003, cham=0.003, back=False), body)
        for pp in EXCL_CM:
            l.add(bm_extrude([(x * 0.0092, y * 0.0092 - 0.002) for x, y in pp], 0.0025, 0.005), legend, mat=HB_F)
        l = Asset('SM_Pillbox_ThreatArrow_' + st, f'Band repeater arrow lens, {"lit: Hazard Red glow (MI_Palette_Lamp), steady" if on else "off: Regolith"}. A notched arrowhead 4.0 W x 2.4 L pointing local +X, 1.0 thick (0.7 sunk, 0.3 proud), chamfer 0.3. One pair for the four arrow sockets (Arrow_Left, Arrow_Right, Arrow_High, Arrow_Low; their +X points inward). No collision.', nocol=True)
        l.add(bm_extrude(arrow, -0.007, 0.003, cham=0.003, back=False), 'HazardRed_Glow' if on else 'Regolith')
    # Review 2 section 3: the pillbox fit puff's particle meshes (NS_PillboxFitPuff, fx_pillbox_puff_build.py)
    f = Asset('SM_FX_Puff_Regolith', 'Dust puff: the SM_FX_Puff icosahedron r 0.10, flat-shaded (Regolith #BFC0C9, MI_Palette, lit, never emissive), about 40 grey under the Hull Cream ceiling. NS_PillboxFitPuff.' + FX_NOTE, nocol=True)
    _ib = bmesh.new()
    bmesh.ops.create_icosphere(_ib, subdivisions=1, radius=0.10)
    f.add(_ib, 'Regolith', **FLAT)
    f = Asset('SM_FX_Shard_Chrome', 'Clatter chip, chrome: SM_FX_Shard\'s shape (a thin triangle 4 cm a side, 0.5 cm thick, ChromeTrim, MI_Palette). NS_PillboxFitPuff Chips (3 cm: scale 0.75).' + FX_NOTE, nocol=True)
    f.add(bm_prism(ngon(0.023, 3), -0.0025, 0.0025), 'ChromeTrim', **FLAT)


def pillbox_meshes():
    global SECTION
    SECTION = 'Pillbox'
    _pb_collar()
    _pb_bubble()
    _pb_band_repeater()
    _pb_barrel()
    _pb_small_parts()
    _pb_ladder()


def _pb_sight_disc_test(w=1280, h=720, fov=90.0, disc=20, step=2):
    """Review 1 pass test, by ray casting: from GunnerEye looking level forward (90 deg horizontal FOV, 1280 x 720),
    which pixels the sight hides (ring, struts, reticle; the clear glass of slot 1 does not count), then the worst
    fraction of a 20 px disc hidden anywhere on the screen, and the column under the reticle down to the repeater."""
    import numpy as np
    from mathutils.bvhtree import BVHTree
    me = ASSETS['SM_Pillbox_Bubble'].obj.data
    me.calc_loop_triangles()
    vs = [v.co.copy() for v in me.vertices]
    tris = []
    for t in me.loop_triangles:
        c = sum((vs[i] for i in t.vertices), Vector()) / 3
        if me.polygons[t.polygon_index].material_index == 1:
            continue                                     # the sight glass and the dome: clear
        if 0.36 < c.x < 0.44 and abs(c.y) < 0.075 and c.z > 0.29:   # above the grip box and dial
            tris.append(t.vertices[:])
    tree = BVHTree.FromPolygons(vs, tris)
    f = (w / 2) / math.tan(math.radians(fov / 2))
    mask = np.zeros((h, w), dtype=bool)
    eye = PB_EYE
    # the sight's angular box (generous), so only those rays are cast
    for py in range(h):
        dz = (h / 2 - py - 0.5) / f
        if not (-0.62 < dz < 0.10):
            continue
        for px in range(w):
            dy = -(px + 0.5 - w / 2) / f                 # screen right = -Y
            if abs(dy) > 0.20:
                continue
            if tree.ray_cast(eye, Vector((1.0, dy, dz)).normalized(), 2.0)[0] is not None:
                mask[py, px] = True
    r = disc / 2
    yy, xx = np.mgrid[-r:r + 1, -r:r + 1]
    ker = ((xx ** 2 + yy ** 2) <= r * r).astype(np.float32)
    ker /= ker.sum()
    from numpy.lib.stride_tricks import sliding_window_view
    win = sliding_window_view(mask.astype(np.float32), ker.shape)[::step, ::step]
    cov = np.einsum('ijkl,kl->ij', win, ker)
    worst = float(cov.max())
    iy, ix = np.unravel_index(int(cov.argmax()), cov.shape)
    # the two strut-to-ring joints (screen): any joint with an 8 px band puts more than half of a disc centred on it
    # behind metal, so the test is also given away from them (disc centres more than 22 px from each joint: the disc's
    # radius plus the band)
    k45 = 0.06 * math.sqrt(0.5)
    jx = [w / 2 + sg * k45 / 0.40 * f for sg in (-1, 1)]
    jy = h / 2 + k45 / 0.40 * f
    cy, cx = np.mgrid[0:cov.shape[0], 0:cov.shape[1]]
    cx = cx * step + r; cy = cy * step + r
    near = np.zeros(cov.shape, dtype=bool)
    for x_ in jx:
        near |= (cx - x_) ** 2 + (cy - jy) ** 2 < 22 ** 2
    worst_away = float(cov[~near].max())
    _wa = np.where(~near, cov, 0.0)
    _ay, _ax = np.unravel_index(int(_wa.argmax()), _wa.shape)
    print(f'PILLBOX SIGHT worst away from the joints at px ({_ax * step + r:.0f}, {_ay * step + r:.0f})')

    col = mask[h // 2:, w // 2 - 10:w // 2 + 10]        # the strip under the aim point, 20 px wide, to the bottom
    rows = [h // 2 + i for i in range(col.shape[0]) if col[i].any()]
    runs, s0 = [], None
    for i, r_ in enumerate(rows):
        if s0 is None:
            s0 = r_
        if i == len(rows) - 1 or rows[i + 1] != r_ + 1:
            runs.append((s0, r_)); s0 = None
    print(f'PILLBOX SIGHT: {int(mask.sum())} px hidden at {w} x {h}, {fov:.0f} deg; worst 20 px disc {worst * 100:.0f} % hidden '
          f'(at px {ix * step + r:.0f}, {iy * step + r:.0f}); away from the two strut joints {worst_away * 100:.0f} % -> '
          f'{"pass" if worst_away <= 0.5 else "FAIL"} (<= 50 %); the strip '
          f'under the aim point is hidden only in rows {runs} (the reticle lines, the ring band)')


def _pb_repeater_check(w=1280, h=720, fov=90.0):
    """Review 2: from GunnerEye at 0, -5 and +5 deg of look (90 deg, 1280 x 720), how much of each band repeater lens
    is on screen and not hidden by the bubble's own parts (struts, grip box, grips, dial, lamps; the glass is clear),
    its size in px, and the strip's top row (the column under the aim point stays clear down to it). Also the strip's
    clearance inside the glass dome."""
    from mathutils.bvhtree import BVHTree
    me = ASSETS['SM_Pillbox_Bubble'].obj.data
    me.calc_loop_triangles()
    vs = [v.co.copy() for v in me.vertices]
    tree = BVHTree.FromPolygons(vs, [t.vertices[:] for t in me.loop_triangles
                                     if me.polygons[t.polygon_index].material_index != 1])
    eye = PB_EYE
    TR = dict(ASSETS['SM_Pillbox_Bubble'].sockets)['ThreatRepeater']
    BR = dict(ASSETS['SM_Pillbox_BandRepeater'].sockets)
    kind = {'Lamp_Rock': 'RockLamp', 'Lamp_Collision': 'CollisionLamp'}
    fpx = (w / 2) / math.tan(math.radians(fov / 2))
    strip = [TR @ v.co for v in ASSETS['SM_Pillbox_BandRepeater'].obj.data.vertices]
    clear = min(math.sqrt(max(PB_DOME_R ** 2 - (v.z - PB_DOME_Z) ** 2, 0.0)) - math.hypot(v.x, v.y) for v in strip if v.z > PB_DOME_Z)
    c = TR.translation
    print(f'PILLBOX REPEATER strip: face centre {math.hypot(c.x, c.z - eye.z) * 100:.0f} cm from the eye, '
          f'{math.degrees(math.atan2(eye.z - c.z, c.x - eye.x)):.1f} deg below level; {clear * 100:.1f} cm inside the dome glass at its tightest')
    fails = 0
    for pitch in (0.0, -5.0, 5.0):
        p_ = math.radians(pitch)
        f_ = Vector((math.cos(p_), 0, math.sin(p_))); u_ = Vector((-math.sin(p_), 0, math.cos(p_))); r_ = Vector((0, -1, 0))

        def scr(q):
            d = q - eye
            z = d.dot(f_)
            return (w / 2 + d.dot(r_) / z * fpx, h / 2 - d.dot(u_) / z * fpx)
        top = min(scr(v)[1] for v in strip)
        out = []
        for sn in ('Arrow_Left', 'Lamp_Rock', 'Lamp_Collision', 'Arrow_High', 'Arrow_Low', 'Arrow_Right'):
            lm = ASSETS[f'SM_Pillbox_{kind.get(sn, "ThreatArrow")}_Off'].obj.data
            M = TR @ BR[sn]
            pts = [M @ v.co for v in lm.vertices if v.co.z > 0.0025]
            ok = 0
            for q in pts:
                x_, y_ = scr(q)
                if not (0 <= x_ <= w and 0 <= y_ <= h):
                    continue
                d = q - eye
                hit = tree.ray_cast(eye, d.normalized(), d.length - 0.002)
                if hit[0] is None:
                    ok += 1
            ys = [scr(q)[1] for q in pts]
            frac = ok / max(len(pts), 1)
            fails += frac < 0.999
            out.append(f'{sn} {frac * 100:.0f} % ({max(ys) - min(ys):.0f} px tall)')
        print(f'PILLBOX REPEATER look {pitch:+.0f} deg: strip top at row {top:.0f} of {h}; ' + ', '.join(out))
    print(f'PILLBOX REPEATER: {"all six lenses whole on screen and unhidden at 0, -5 and +5 deg" if not fails else f"{fails} lens views short"}')


def pillbox_post_build():
    for nm, a in ASSETS.items():
        if a.section == 'Pillbox':
            b = PB_BUDGET.get(nm)
            print(f'PILLBOX TRIS {nm}: {a.tris}' + (f' / {b}' + (' OVER' if a.tris > b else '') if b else ''))
    # sight lines from GunnerEye (TF): the lowest clear look past the band rim, and the barrels' clearance over the hull
    eye = Vector((0, 0, 0.12)) + PB_EYE
    rim = Vector((0.78, 0, 0.12 + 0.16))
    print(f'PILLBOX EYE: HF Z {370 + eye.z * 100:.0f}; band rim {math.degrees(math.atan2(rim.z - eye.z, rim.x)):.1f} deg from level '
          f'(the -5 deg look limit sees past it); dome top {370 + (0.12 + PB_DOME_Z + PB_DOME_R) * 100:.0f}')
    # Review 1: the hung placard against heads, the hatch opening and both ladders (TF, m)
    pl_t = math.radians(PB_PLACARD_TILT)
    pl_bot = PB_PLACARD.z - 0.055 * math.sin(pl_t)
    pl_x0 = PB_PLACARD.x - 0.055 * math.cos(pl_t)
    pl_x1 = PB_PLACARD.x + 0.055 * math.cos(pl_t)
    pl_y0, pl_y1 = PB_PLACARD.y - 0.20, PB_PLACARD.y + 0.20
    pl_top = PB_PLACARD.z + 0.055 * math.sin(pl_t)
    ceil_out = 1.50 + math.sqrt(4.0 - pl_y1 * pl_y1) - 3.70
    r_in = math.hypot(pl_y0, min(abs(pl_x0), abs(pl_x1)) if pl_x0 * pl_x1 > 0 else 0.0)
    for nm in ('SM_Pillbox_RopeLadder_Rolled', 'SM_Pillbox_RopeLadder_Down'):     # ladder meshes: pivot TF (0, 0, -0.28)
        vs_ = [v.co + Vector((0, 0, -0.28)) for v in ASSETS[nm].obj.data.vertices]
        aft_x = min(v.x for v in vs_)
        over = [v for v in vs_ if pl_x0 - 0.05 < v.x < pl_x1 + 0.05 and pl_y0 - 0.05 < abs(v.y) < pl_y1 + 0.05]
        top_over = max((v.z for v in over), default=None)
        print(f'PILLBOX PLACARD vs {nm}: the ladder reaches aft to X {aft_x * 100:.1f}; '
              + (f'under the plate (X {pl_x0 * 100:.0f}..{pl_x1 * 100:.0f} +-5) its highest point is HF {370 + top_over * 100:.0f}, '
                 f'{(pl_bot - top_over) * 100:.0f} cm under the plate' if over else f'nothing of it within 5 cm of the plate (X and Y); its outermost Y is {max(abs(v.y) for v in vs_) * 100:.1f}, '
                   f'{(pl_y0 - max(abs(v.y) for v in vs_)) * 100:.1f} cm inboard of the plate'))
    print(f'PILLBOX PLACARD: bottom edge HF {370 + pl_bot * 100:.0f} (a standing pawn, half height 96, tops out at HF 192; '
          f'the rule is above 210); plate X {pl_x0 * 100:.1f}..{pl_x1 * 100:.1f}, Y {pl_y0 * 100:.0f}..{pl_y1 * 100:.0f}: '
          f'{(r_in - 0.53) * 100:.1f} cm clear of the hatch ring (r 53), {(abs(PB_PLACARD.y) - 0.20 - 0.20) * 100:.0f} cm '
          f'clear of the dome lights (crown, r 20) sideways; its top edge {(ceil_out - pl_top) * 100:.1f} cm under the ceiling '
          f'at the outboard corner')
    _pb_repeater_check()
    _pb_sight_disc_test()
    for p in (-5.0, 0.0):
        tip = Vector((0, 0, 0.12 + PB_BARREL_Z)) + Vector((math.cos(math.radians(p)), 0, math.sin(math.radians(p)))) * 1.0
        print(f'PILLBOX BARREL at {p:+.0f} deg: muzzle HF Z {370 + tip.z * 100:.0f} (hull crown 370; the hull falls away off the crown)')


# ================================================================ previews (own collection, render-hidden outside pillbox_renders)
def pillbox_previews():
    global PBC
    PBC = bpy.data.collections.new('PreviewPillbox')
    scene.collection.children.link(PBC)
    PBC.hide_render = True
    start = {o.name for o in PREVIEW.objects}
    TFm = SLM @ T(15.0, 0, SH_WALL + SH_OR)
    PB['TF'] = TFm
    PB['collar'] = inst('SM_Pillbox_Collar', TFm)
    PB['bubble'] = inst('SM_Pillbox_Bubble', TFm @ T(0, 0, 0.12))
    PB['barrels'] = [inst('SM_Pillbox_Barrel', Matrix.Identity(4)) for _ in range(2)]
    PB['needle'] = inst('SM_Pillbox_HeatNeedle', Matrix.Identity(4))
    PB['safe'] = inst('SM_Pillbox_Lamp_Safe_Off', Matrix.Identity(4))
    PB['hot'] = inst('SM_Pillbox_Lamp_Hot_Off', Matrix.Identity(4))
    PB['ladder'] = inst('SM_Pillbox_RopeLadder_Down', TFm @ T(0, 0, -0.28))
    # the threat repeater (Review 2): the band strip and its lenses (ROCK and LEFT lit) on the bubble's ThreatRepeater
    PB['tbar'] = inst('SM_Pillbox_BandRepeater', Matrix.Identity(4))
    PB['tlens'] = [(sn, inst(f'SM_Pillbox_{kind}_' + ('On' if sn in ('Lamp_Rock', 'Arrow_Left') else 'Off'),
                             Matrix.Identity(4))) for sn, kind in TB_LENS]
    # the gunner stand-in: orange suit legs hanging into the cabin, Ink boots on the footrest (preview only)
    PB['legs'] = pv_mesh('pv_pb_legs', [(bm_box(0.42, 0.13, 0.14, 0.03, 1), 'ShuttleOrange', T(0.12, sy * 0.09, -0.27)) for sy in (-1, 1)]
                         + [(bm_box(0.13, 0.12, 0.52, 0.03, 1), 'ShuttleOrange', T(0.28, sy * 0.09, -0.58) @ R(0, -8, 0)) for sy in (-1, 1)]
                         + [(bm_box(0.24, 0.11, 0.09, 0.03, 1), 'Ink', T(0.30, sy * 0.09, -0.86)) for sy in (-1, 1)]
                         + [(bm_box(0.24, 0.38, 0.40, 0.05, 1), 'ShuttleOrange', T(-0.06, 0, -0.08))]
                         + [(bm_sphere(0.12, 12, 8), 'HullCream', T(0.02, 0, 0.26))])
    PB['bolts'] = [inst('SM_Pillbox_Bolt', Matrix.Identity(4)) for _ in range(3)]
    PB['rock'] = inst('SM_Asteroid_Small_01', Matrix.Identity(4))
    # parts lineup on a slab off the port side (rolled ladder, barrel, bolt, lamps)
    LX = SLM @ T(15.0, 9.0, 0.0)
    PB['LX'] = LX
    pv_mesh('pv_pb_slab', [(bm_box(4.0, 2.0, 0.05), 'StationPanel', LX @ T(0, 0, -0.025))])
    inst('SM_Pillbox_RopeLadder_Rolled', LX @ T(-1.2, 0, 1.75))
    inst('SM_Pillbox_Barrel', LX @ T(0.0, 0.3, 0.6) @ R(0, -10, 0))
    inst('SM_Pillbox_Bolt', LX @ T(0.9, -0.3, 0.6))
    for k, nm in enumerate(('SM_Pillbox_Lamp_Safe_Off', 'SM_Pillbox_Lamp_Safe_On', 'SM_Pillbox_Lamp_Hot_Off', 'SM_Pillbox_Lamp_Hot_On')):
        inst(nm, LX @ T(-0.3 + 0.12 * k, -0.6, 0.4) @ R(0, -60, 0) @ Matrix.Diagonal((3, 3, 3, 1)))
    pv_mesh('pv_pb_lampblock', [(bm_box(0.6, 0.2, 0.4), 'PanelSlate', LX @ T(-0.12, -0.6, 0.2))])
    for o in [o for o in PREVIEW.objects if o.name not in start]:
        PREVIEW.objects.unlink(o)
        PBC.objects.link(o)


def pb_pose(yaw, pitch, heat=0.3, hot=False, safe=False, bolts=None, rock=None):
    """Turn the preview bubble, pitch the barrels, set the needle and lamps; bolts = list of distances (m) along the
    port barrel's aim; rock = distance for the small rock on that line."""
    TFm = PB['TF']
    BB = TFm @ T(0, 0, 0.12) @ R(0, 0, yaw)
    PB['bubble'].matrix_world = BB
    for o, s in zip(PB['barrels'], ('Barrel_L', 'Barrel_R')):
        o.matrix_world = BB @ sk('SM_Pillbox_Bubble', s) @ R(0, -pitch, 0)
    PB['needle'].matrix_world = BB @ sk('SM_Pillbox_Bubble', 'HeatNeedle') @ R(0, 0, PB_HEAT(heat))
    PB['safe'].data = ASSETS['SM_Pillbox_Lamp_Safe_' + ('On' if safe else 'Off')].obj.data
    PB['hot'].data = ASSETS['SM_Pillbox_Lamp_Hot_' + ('On' if hot else 'Off')].obj.data
    PB['safe'].matrix_world = BB @ sk('SM_Pillbox_Bubble', 'Lamp_Safe')
    PB['hot'].matrix_world = BB @ sk('SM_Pillbox_Bubble', 'Lamp_Hot')
    PB['legs'].matrix_world = BB
    TB_ = BB @ sk('SM_Pillbox_Bubble', 'ThreatRepeater')
    PB['tbar'].matrix_world = TB_
    for sn, o in PB['tlens']:
        o.matrix_world = TB_ @ sk('SM_Pillbox_BandRepeater', sn)
    mz = PB['barrels'][0].matrix_world @ sk('SM_Pillbox_Barrel', 'Muzzle')
    d = mz.to_3x3() @ Vector((1, 0, 0))
    for o, dist in zip(PB['bolts'], bolts or []):
        o.matrix_world = T(*(mz.translation + d * dist)) @ mz.to_3x3().to_4x4()
        o.hide_render = False
    for o in PB['bolts'][len(bolts or []):]:
        o.hide_render = True
    if rock:
        PB['rock'].matrix_world = T(*(mz.translation + d * rock))
    PB['rock'].hide_render = not rock
    return BB


def pillbox_renders():
    if os.environ.get('PILLBOX_NORENDER'):
        return
    SLC.hide_render = False
    PBC.hide_render = False
    hidden = [o for o in SLC.objects if o.data is not None and o.data.name in ('SM_ShipExt_PillboxCap', 'SM_Cabin_CeilingHatch')]
    for o in hidden:
        o.hide_render = True
    lights = []

    def lamp(loc, e=150):
        pl = bpy.data.lights.new(f'PBLamp{len(lights)}', 'POINT'); pl.energy = e; pl.color = lin('FFF6D8')[:3]; pl.shadow_soft_size = 0.3
        po = bpy.data.objects.new(pl.name, pl); scene.collection.objects.link(po); po.location = tuple(SLM @ Vector(loc))
        lights.append(po)
    for x in (13.0, 16.5):
        lamp((x, 0, 2.6), 120)
    lamp((15.0, 9.0, 2.5), 200)
    W = lambda v: tuple(SLM @ Vector(v))
    tiles = []

    def ts(loc, target, lens_=30):
        tiles.append(f'_pb{len(tiles):02d}.png')
        shot(tiles[-1], W(loc), W(target), lens_)

    def tv(E, fwd, hfov=90.0):
        tiles.append(f'_pb{len(tiles):02d}.png')
        cam_d.sensor_fit = 'HORIZONTAL'
        cam.location = tuple(E)
        cam.rotation_euler = Vector(fwd).normalized().to_track_quat('-Z', 'Y').to_euler()
        cam_d.angle = math.radians(hfov)
        scene.render.filepath = os.path.join(OUT, 'Renders', tiles[-1])
        bpy.ops.render.render(write_still=True)
        cam_d.sensor_fit = 'AUTO'

    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    depot = bpy.data.objects.get('pv_sl_depot')
    if depot:
        depot.hide_render = True
    PB['legs'].hide_render = True
    pb_pose(30, 14, bolts=[6.0, 18.0, 30.0], rock=46.0)
    ts((25.0, 11.0, 8.5), (14.0, 0, 3.4), 30)                    # 1. the ship, the bubble turned to port, firing
    pb_pose(25, 10)
    ts((17.4, 2.9, 5.2), (15.0, 0.1, 4.05), 32)                  # 2. the turret close up
    pb_pose(0, 0)
    PB['legs'].hide_render = False
    ts((12.6, -0.7, 1.55), (15.0, 0.0, 2.7), 18)                 # 3. the cabin: ladder down, the gunner's boots
    PB['legs'].hide_render = True
    BB = pb_pose(0, 0, heat=0.55, bolts=[4.0, 16.0])
    eye = (BB @ sk('SM_Pillbox_Bubble', 'GunnerEye')).translation
    tv(eye, (1, 0, -0.02), 90.0)                                  # 4. the gunner's eye forward (90 deg)
    BB = pb_pose(180, 14, heat=0.92, hot=True)
    eye = (BB @ sk('SM_Pillbox_Bubble', 'GunnerEye')).translation
    tv(eye, (-1, 0, 0.12), 90.0)                                  # 5. the gunner's eye aft: fin, mast, the collar limit
    pb_pose(0, 0)
    LX = PB['LX']
    shot(tiles.append(f'_pb{len(tiles):02d}.png') or tiles[-1], tuple((LX @ T(-0.2, -3.2, 1.3)).translation),
         tuple((LX @ T(-0.2, 0, 0.75)).translation), 28)          # 6. parts: rolled ladder and cord, barrel, bolt, lamps
    BB = pb_pose(0, 0, heat=0.3, safe=True)
    eye = (BB @ sk('SM_Pillbox_Bubble', 'GunnerEye')).translation
    tv(eye, (1, 0, -0.75), 70.0)                                  # 7. the gunner looks down: grip box, SAFE, band repeater
    PB['ladder'].data = ASSETS['SM_Pillbox_RopeLadder_Rolled'].obj.data
    ts((12.6, -0.7, 1.55), (15.0, 0.0, 2.7), 18)                 # 8. P1: the cabin, nobody up: rolled ladder, cord, placard
    PB['ladder'].data = ASSETS['SM_Pillbox_RopeLadder_Down'].obj.data
    pb_pose(0, 0)
    contact_sheet(tiles, 3, '34_Pillbox.png', '34_Pillbox_Gray.png')
    tiles.clear()
    # Review 1 / 2 checks at game resolution: the gunner's view at 0, -5 and +5 deg (90 deg, 1280 x 720; on the band
    # repeater ROCK, COLLISION, LEFT and HIGH lit, RIGHT and LOW off) and the placard from the aisle 2.5 m aft of the
    # hatch at standing eye height (HF 160)
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
    kinds = dict(TB_LENS)
    lit = {'Lamp_Rock', 'Lamp_Collision', 'Arrow_Left', 'Arrow_High'}
    for sn, o in PB['tlens']:
        o.data = ASSETS[f'SM_Pillbox_{kinds[sn]}_' + ('On' if sn in lit else 'Off')].obj.data
    BB = pb_pose(0, 0, heat=0.3, safe=True)
    eye = (BB @ sk('SM_Pillbox_Bubble', 'GunnerEye')).translation
    for fn_, p_ in (('34_Pillbox_GunnerSight_1280.png', 0.0), ('34_Pillbox_GunnerSight_Down_1280.png', -5.0),
                    ('34_Pillbox_GunnerSight_Up_1280.png', 5.0)):
        tv(eye, (math.cos(math.radians(p_)), 0, math.sin(math.radians(p_))), 90.0)   # renders to the next _pbNN tile name
        os.replace(os.path.join(OUT, 'Renders', tiles[-1]), os.path.join(OUT, 'Renders', fn_))
    tiles.clear()
    pl = (PB['TF'] @ PB_PLACARD.to_4d()).to_3d()
    PB['ladder'].data = ASSETS['SM_Pillbox_RopeLadder_Rolled'].obj.data          # nobody up: the cord hangs
    shot('34_Pillbox_Placard_Aisle.png', W((15.0 - 2.5, 0.0, 1.60)), tuple(pl), 30)
    shot('34_Pillbox_Placard_Aisle_Close.png', W((15.0 - 2.5, 0.0, 1.60)), tuple(pl), 85)   # the same eye, zoomed   # the same eye, zoomed
    PB['ladder'].data = ASSETS['SM_Pillbox_RopeLadder_Down'].obj.data
    for sn, o in PB['tlens']:
        o.data = ASSETS[f'SM_Pillbox_{kinds[sn]}_' + ('On' if sn in ('Lamp_Rock', 'Arrow_Left') else 'Off')].obj.data
    scene.render.resolution_x, scene.render.resolution_y = 800, 450
    for o in hidden:
        o.hide_render = False
    if depot:
        depot.hide_render = False
    for o in lights:
        bpy.data.objects.remove(o, do_unlink=True)
    PBC.hide_render = True
    SLC.hide_render = True
    scene.render.resolution_x, scene.render.resolution_y = 1600, 900
