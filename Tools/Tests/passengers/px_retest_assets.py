# Editor (stage 7 retest prep): clear the passenger BP's body material overrides (code sets looks), seat mesh not a
# step-up, rack frame tagged PaxNotFloor, ship interior volume trimmed to the cabin (y -395..-1600). Saves.
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary
L = []
def comp(bp, name):
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        o = SDL.get_object(SDL.get_data(h))
        if o and o.get_name() == name:
            return o
bp = unreal.load_asset('/Game/Passengers/BP_PassengerCharacter')
m = comp(bp, 'CharacterMesh0')
for i in range(len(m.get_editor_property('override_materials'))):
    m.set_material(i, None)
m.set_editor_property('override_materials', [])
L.append('pax overrides now %s' % [x.get_name() if x else None for x in m.get_editor_property('override_materials')])
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
seat = unreal.load_asset('/Game/Passengers/BP_PassengerSeat')
sm = comp(seat, 'SeatMesh')
sm.set_editor_property('can_character_step_up_on', unreal.CanBeCharacterBase.ECB_NO)
L.append('seat stepup %s' % sm.get_editor_property('can_character_step_up_on'))
unreal.BlueprintEditorLibrary.compile_blueprint(seat)
for a in unreal.EditorLevelLibrary.get_all_level_actors():
    lb = a.get_actor_label()
    if lb == 'PX_LuggageRack_Frame':
        tags = list(a.tags)
        if 'PaxNotFloor' not in [str(t) for t in tags]:
            tags.append(unreal.Name('PaxNotFloor'))
        a.tags = tags
        a.static_mesh_component.set_editor_property('can_character_step_up_on', unreal.CanBeCharacterBase.ECB_NO)
        L.append('rack frame tags %s' % [str(t) for t in a.tags])
    if lb == 'PF_ShipInteriorVolume':
        boxes = a.get_components_by_class(unreal.BoxComponent)
        L.append('volume comps %s' % [(b.get_name(), str(b.get_editor_property('relative_location')), str(b.get_unscaled_box_extent()), str(b.get_editor_property('relative_scale3d'))) for b in boxes])
        L.append('volume root %s scale %s' % (a.root_component.get_name(), a.get_actor_scale3d()))
out('\n'.join(L))
