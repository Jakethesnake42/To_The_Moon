sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary
L = []
for p in ['/Game/Passengers/BP_SeatBeltSign', '/Game/Cargo/BP_Bag_CarryOn', '/Game/Cargo/BP_Bag_Trunk', '/Game/Passengers/BP_PassengerSeat']:
    bp = unreal.load_asset(p)
    r = []
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        o = SDL.get_object(SDL.get_data(h))
        if o:
            extra = ''
            if isinstance(o, unreal.TextRenderComponent): extra = ' txt=%s vis=%s loc=%s' % (o.get_editor_property('text'), o.get_editor_property('visible'), o.get_editor_property('relative_location'))
            if isinstance(o, unreal.StaticMeshComponent): extra = ' sm=%s' % (o.get_editor_property('static_mesh').get_name() if o.get_editor_property('static_mesh') else None)
            r.append('%s(%s)%s' % (o.get_name(), o.get_class().get_name(), extra))
    L.append(p + ': ' + ' | '.join(r))
out('\n'.join(L))
