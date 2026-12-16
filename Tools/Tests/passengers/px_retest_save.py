ok = []
for p in ['/Game/Passengers/BP_PassengerCharacter', '/Game/Passengers/BP_PassengerSeat']:
    ok.append((p, unreal.EditorAssetLibrary.save_asset(p, only_if_is_dirty=False)))
ok.append(('map', unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)))
out(str(ok))
