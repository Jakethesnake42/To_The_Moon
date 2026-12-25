# Stage 17 V1: logs the path of every CrewVitalsComponent in every PIE world, so "obj dump <path>" can read replicated values.
import unreal
def run():
    for c in unreal.ObjectIterator(unreal.ActorComponent) if hasattr(unreal, 'ObjectIterator') else []:
        pass
    seen = 0
    for w in unreal.EditorLevelLibrary.get_pie_worlds(False) if hasattr(unreal.EditorLevelLibrary, 'get_pie_worlds') else []:
        for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
            for comp in a.get_components_by_class(unreal.ActorComponent):
                if 'Vitals' in comp.get_class().get_name():
                    unreal.log('[V1P] %s | %s' % (w.get_name(), comp.get_path_name())); seen += 1
    unreal.log('[V1P] done %d' % seen)
