# F6e-2: the Gibby Jets input assets (Docs/EVA_Plan.md "F6e: Suit thrusters", Controls). Creates (or updates)
# IA_EvaUp, IA_EvaDown and IA_EvaHold in /Game/Input/Actions (Digital, Consume Input OFF), maps them in IMC_Default
# (Left Shift, Left Ctrl, Space Bar: the same context as IA_Brace on Left Ctrl and IA_Jump on Space, so one key drives
# both actions and none swallows the other) and sets them on BP_FirstPersonCharacter's EvaUpAction / EvaDownAction /
# EvaHoldAction slots. Safe to run again (no duplicate mappings). The character's runtime fallback stays for any slot
# left empty.
#
# Headless, with the editor CLOSED:
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Tools/Input/make_eva_jet_inputs.py" -unattended -nop4 -nosplash
# Prints EVAINPUT lines; the last one is EVAINPUT DONE or EVAINPUT FAIL.
import unreal

ACTIONS_DIR = '/Game/Input/Actions'
IMC_PATH = '/Game/Input/IMC_Default'
BP_PATH = '/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter'

# (asset name, key, character slot)
JETS = [
    ('IA_EvaUp', 'LeftShift', 'EvaUpAction'),
    ('IA_EvaDown', 'LeftControl', 'EvaDownAction'),
    ('IA_EvaHold', 'SpaceBar', 'EvaHoldAction'),
]

fails = []


def log(text):
    unreal.log('EVAINPUT ' + text)


def make_key(name):
    key = unreal.Key()
    key.import_text(name)
    return key


def imc_mappings(context):
    # The mapping list moved into DefaultKeyMappings in newer engines; take whichever this one has
    for getter in (lambda: context.get_editor_property('default_key_mappings').get_editor_property('mappings'),
                   lambda: context.get_editor_property('mappings')):
        try:
            return list(getter())
        except Exception:
            continue
    return []


def get_or_make_action(name):
    path = '%s/%s' % (ACTIONS_DIR, name)
    action = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if action is None:
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        action = tools.create_asset(name, ACTIONS_DIR, unreal.InputAction, unreal.InputAction_Factory())
        log('created %s' % path)
    action.set_editor_property('value_type', unreal.InputActionValueType.BOOLEAN)
    action.set_editor_property('consume_input', False)
    unreal.EditorAssetLibrary.save_loaded_asset(action, False)
    return action


imc = unreal.load_asset(IMC_PATH)
if imc is None:
    fails.append('no %s' % IMC_PATH)

actions = {}
for name, key_name, slot in JETS:
    action = get_or_make_action(name)
    if action is None:
        fails.append('could not make %s' % name)
        continue
    actions[slot] = action
    if imc is None:
        continue
    mapped = False
    for mapping in imc_mappings(imc):
        if mapping.action == action:
            mapped = True
            break
    if not mapped:
        imc.map_key(action, make_key(key_name))
        log('mapped %s to %s in IMC_Default' % (name, key_name))
    else:
        log('%s already mapped in IMC_Default' % name)

if imc is not None:
    unreal.EditorAssetLibrary.save_loaded_asset(imc, False)

bp = unreal.load_asset(BP_PATH)
if bp is None:
    fails.append('no %s' % BP_PATH)
else:
    cdo = unreal.get_default_object(bp.generated_class())
    for slot, action in actions.items():
        cdo.set_editor_property(slot, action)
        log('BP_FirstPersonCharacter.%s = %s' % (slot, action.get_name()))
    unreal.EditorAssetLibrary.save_loaded_asset(bp, False)

log('FAIL ' + '; '.join(fails) if fails else 'DONE')
