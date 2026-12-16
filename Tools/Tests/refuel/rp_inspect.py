# Stage 5/6 setup survey: mesh bounds and sockets, the level's fuel port and depot actors. Loads Lvl_CargoRun.
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
if ues.get_editor_world().get_path_name().split('.')[0] != '/Game/Maps/Test/Lvl_CargoRun':
    les.load_level('/Game/Maps/Test/Lvl_CargoRun')
L = []
M = '/Game/Art/FirstPlayable/Meshes/'
for n in ('SM_Fuel_Nozzle', 'SM_Fuel_Pump', 'SM_Fuel_HoseSegment', 'SM_Fuel_ShipPort', 'SM_Ctrl_Lever_Base', 'SM_Ctrl_Lever_Handle', 'SM_Ctrl_Toggle_Base', 'SM_Ctrl_Toggle_Arm', 'SM_Ctrl_Button_Base', 'SM_Ctrl_Button_Cap_Green'):
    m = unreal.load_asset(M + n)
    b = m.get_bounding_box()
    socks = [str(x) for x in m.get_socket_names()] if hasattr(m, 'get_socket_names') else []
    for s in []:
        socks.append('%s@%s/%s' % (s.get_editor_property('socket_name'), s.get_editor_property('relative_location'), s.get_editor_property('relative_rotation')))
    L.append('%s min (%.1f,%.1f,%.1f) max (%.1f,%.1f,%.1f) sockets %s mats %d' % (n, b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z, socks, len(m.get_editor_property('static_materials'))))
w = ues.get_editor_world()
for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
    lab = a.get_actor_label()
    cn = a.get_class().get_name()
    if 'Fuel' in cn or 'Fuel' in lab or 'Nozzle' in lab or lab.startswith('AR_') or 'Exterior' in cn or 'Sign' in lab:
        l = a.get_actor_location(); r = a.get_actor_rotation()
        L.append('%s [%s] (%.0f,%.0f,%.0f) yaw %.0f pitch %.0f roll %.0f tags %s' % (lab, cn, l.x, l.y, l.z, r.yaw, r.pitch, r.roll, [str(t) for t in a.tags]))
out('INSPECT\n' + '\n'.join(L))
