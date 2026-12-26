"""R3-M1 lamp tuning (editor-operator). Logs "[R3L] ...".

  import r3_lamp as L; L.show()                       # Color and Glow of MI_RefuelLamp_Off/Green/Red
  L.set_mi('Green', color=(0.012, 0.434, 0.195), glow=2.0)   # live, also during PIE (save after PIE: L.save())
  L.steady('Red')     # each PIE world's pump station shows <Red|Green|Off> wherever it would show green
  L.steady(None)      # back to MI_RefuelLamp_Green
The steady trick sets LampGreenMaterial on the runtime station actor in each world: a local visual only, no RPC.
"""
import unreal
import cargo_driver as d

MEL = unreal.MaterialEditingLibrary
P = '/Game/Refuel/MI_RefuelLamp_'


def log(m):
    unreal.log('[R3L] ' + m)


def mi(n):
    return unreal.load_asset(P + n)


def show():
    for n in ('Off', 'Green', 'Red'):
        m = mi(n)
        c = MEL.get_material_instance_vector_parameter_value(m, 'Color')
        g = MEL.get_material_instance_scalar_parameter_value(m, 'Glow')
        log('MI %s Color (%.3f, %.3f, %.3f) Glow %.2f' % (n, c.r, c.g, c.b, g))


def set_mi(n, color=None, glow=None):
    m = mi(n)
    if color is not None:
        MEL.set_material_instance_vector_parameter_value(m, 'Color', unreal.LinearColor(color[0], color[1], color[2], 1))
    if glow is not None:
        MEL.set_material_instance_scalar_parameter_value(m, 'Glow', float(glow))
    MEL.update_material_instance(m)
    show()


def save():
    for n in ('Green', 'Red'):
        unreal.EditorAssetLibrary.save_loaded_asset(mi(n), False)
    log('saved MI_RefuelLamp_Green and _Red')
    show()


def steady(n):
    m = mi(n or 'Green')
    for w in ('server', 'client'):
        for s in unreal.GameplayStatics.get_all_actors_of_class(d.pc(w), unreal.FuelPumpStation):
            s.set_editor_property('LampGreenMaterial', m)
    log('steady %s on both worlds' % (n or 'Green (normal)'))


def roughness(v=None):
    """Log (and with v, set and recompile) the Roughness constant of M_RefuelLamp, the lamps' parent. Not saved."""
    m = unreal.load_asset('/Game/Refuel/M_RefuelLamp')
    node = None
    for e in unreal.MaterialEditingLibrary.get_material_property_input_node(m, unreal.MaterialProperty.MP_ROUGHNESS), :
        node = e
    if node is None:
        log('M_RefuelLamp: no roughness input')
        return
    if v is not None:
        node.set_editor_property('r', float(v))
        unreal.MaterialEditingLibrary.recompile_material(m)
    log('M_RefuelLamp roughness %.2f' % node.get_editor_property('r'))


def save_parent():
    unreal.EditorAssetLibrary.save_loaded_asset(unreal.load_asset('/Game/Refuel/M_RefuelLamp'), False)
    log('saved M_RefuelLamp')
