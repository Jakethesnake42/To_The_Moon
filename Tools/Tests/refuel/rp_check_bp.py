sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem); S = unreal.SubobjectDataBlueprintFunctionLibrary
r = []
for n in ('/Game/Refuel/BP_DepotNozzle', '/Game/Refuel/BP_FuelPumpStation'):
    bp = unreal.load_asset(n)
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        o = S.get_object(S.get_data(h))
        r.append('%s: %s %s' % (n.split('/')[-1], o.get_name() if o else None, o.get_class().get_name() if o else ''))
        if o and o.get_class().get_name() == 'CargoItemComponent':
            r.append('  id %s counts %s' % (o.get_editor_property('ManifestId'), o.get_editor_property('bCountsOnManifest')))
out('BPCHECK\n' + '\n'.join(r))
