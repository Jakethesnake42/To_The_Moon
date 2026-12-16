# Editor: list components of the seat and passenger Blueprints with mesh/material/transform (stage 7 retest).
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary
L = []
for p in ['/Game/Passengers/BP_PassengerSeat', '/Game/Passengers/BP_PassengerCharacter']:
    bp = unreal.load_asset(p)
    if not bp:
        L.append(p + ': MISSING'); continue
    L.append(p + ':')
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        dd = SDL.get_data(h)
        o = SDL.get_object(dd)
        if not o: continue
        s = '  %s (%s) native=%s' % (o.get_name(), o.get_class().get_name(), SDL.is_native_component(dd))
        if isinstance(o, unreal.SceneComponent):
            par = o.get_attach_parent()
            s += ' parent=%s sock=%s loc=%s rot=%s scl=%s' % (par.get_name() if par else None, o.get_attach_socket_name(), o.get_editor_property('relative_location'), o.get_editor_property('relative_rotation'), o.get_editor_property('relative_scale3d'))
        if isinstance(o, unreal.StaticMeshComponent):
            sm = o.get_editor_property('static_mesh')
            s += ' sm=%s ovr=%s' % (sm.get_name() if sm else None, [m.get_name() if m else None for m in o.get_editor_property('override_materials')])
        if isinstance(o, unreal.SkeletalMeshComponent):
            s += ' ovr=%s' % ([m.get_name() if m else None for m in o.get_editor_property('override_materials')],)
        L.append(s)
    cdo = unreal.get_default_object(bp.generated_class())
    if isinstance(cdo, unreal.PassengerCharacter):
        L.append('  HatMeshes=%s' % [m.get_name() if m else None for m in cdo.get_editor_property('HatMeshes')])
out('\n'.join(L))
