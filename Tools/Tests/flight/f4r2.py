"""F4 round 2 helpers (PIE, through the bridge). editor-operator.
  f4r2.glass(name, visible)   hide/show the windshield glass actor (FD_WindshieldGlass) in that player's PIE world only.
  f4r2.mat(name)              log the glass material and its OpacityBase / OpacityGlint on that machine.
  f4r2.decor(name)            log the rock ISMs: mesh, material on slot 0 (hazard MI_Palette_Rock vs decor MI_Palette).
"""
import unreal
import cargo_driver as d
import pf_driver as p


def log(msg):
    unreal.log("[F4R2] " + msg)


def glass(name, visible):
    a = p.actor(d.pc(name), 'FD_WindshieldGlass')
    a.set_actor_hidden_in_game(not visible)
    log('glass %s visible %s (%s)' % (name, visible, a.get_name()))


def mat(name):
    a = p.actor(d.pc(name), 'FD_WindshieldGlass')
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        m = c.get_material(0)
        base = m
        while isinstance(base, unreal.MaterialInstance):
            base = base.get_editor_property('parent')
        vals = []
        for pn in ('OpacityBase', 'OpacityGlint'):
            try:
                vals.append('%s=%.3f' % (pn, unreal.MaterialEditingLibrary.get_material_default_scalar_parameter_value(base, pn)))
            except Exception as e:
                vals.append('%s=? %s' % (pn, e))
        log('glass %s comp %s mesh %s mat %s base %s %s' % (name, c.get_name(), c.static_mesh.get_name() if c.static_mesh else None,
                                                           m.get_name() if m else None, base.get_name() if base else None, ' '.join(vals)))


def decor(name):
    a = unreal.GameplayStatics.get_all_actors_of_class(d.pc(name), unreal.AsteroidFieldActor)
    if not a:
        log('no field actor'); return
    for c in a[0].get_components_by_class(unreal.InstancedStaticMeshComponent):
        m = c.get_material(0)
        n = c.get_instance_count()
        drawn = sum(1 for i in range(n) if c.get_instance_transform(i, True).scale3d.x > 1e-3)
        log('ISM %s mesh %s mat %s n %d drawn %d' % (c.get_name(), c.static_mesh.get_name() if c.static_mesh else None,
                                                    m.get_name() if m else None, n, drawn))
