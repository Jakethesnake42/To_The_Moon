"""Switch-on S2 (Docs/SwitchOn_Plan.md section 5): which sounds in /Game/Audio/SFX nothing plays.

A static pass, no Unreal needed (run it from anywhere):
  python Tools/Audio/audit_unplayed_sfx.py [--all]

For every Content/Audio/SFX/SFX_*.uasset it looks for a reference:
  - code: the name in any Source/**/*.cpp|.h (also a numbered family built in code: SFX_WeldCrackle_01 counts when the
    code names "SFX_WeldCrackle_" or "SFX_WeldCrackle"), or the bare name as a string literal ("WeldBuzz") for the
    helpers that build "/Game/Audio/SFX/SFX_%s" (URepairSfxSubsystem), or
  - content: the package path /Game/Audio/SFX/<name> inside any other .uasset or .umap under Content/ (a Blueprint
    default, a placed ambient sound, a material or sound cue).
Prints the sounds with neither (UNREFERENCED), then a count. --all also lists where each referenced sound is used.
A reference is not proof that the sound plays (a dead branch, a property nobody reads), so the README row still says how
each one is heard; but a sound with no reference never plays.
"""
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
SFX_DIR = os.path.join(ROOT, 'Content', 'Audio', 'SFX')
SOURCE = os.path.join(ROOT, 'Source')
CONTENT = os.path.join(ROOT, 'Content')


def _sfx_names():
    return sorted(f[:-7] for f in os.listdir(SFX_DIR) if f.startswith('SFX_') and f.endswith('.uasset'))


def _code_text():
    texts = {}
    for base, _, files in os.walk(SOURCE):
        for f in files:
            if f.endswith(('.cpp', '.h')):
                p = os.path.join(base, f)
                with open(p, encoding='utf-8', errors='replace') as fh:
                    texts[os.path.relpath(p, ROOT)] = fh.read()
    return texts


def _content_blobs():
    blobs = {}
    sfx = os.path.normcase(SFX_DIR)
    for base, _, files in os.walk(CONTENT):
        if os.path.normcase(base).startswith(sfx):
            continue
        for f in files:
            if f.endswith(('.uasset', '.umap')):
                p = os.path.join(base, f)
                with open(p, 'rb') as fh:
                    data = fh.read()
                if data.startswith(b'version https://git-lfs'):
                    print(f'WARNING {os.path.relpath(p, ROOT)} is an LFS pointer (run git lfs pull): not searched')
                    continue
                blobs[os.path.relpath(p, ROOT)] = data
    return blobs


def audit(show_all=False):
    names = _sfx_names()
    code = _code_text()
    blobs = _content_blobs()
    silent = []
    for name in names:
        family = re.sub(r'_\d+$', '', name)
        keys = {name} | ({family, family + '_'} if family != name else set())
        bare = '"' + name[4:] + '"'
        in_code = sorted(p for p, t in code.items()
                         if bare in t or any(re.search(r'\b' + re.escape(k) + (r'\b' if k == name else ''), t) for k in keys))
        needle = ('/Game/Audio/SFX/' + name).encode()
        in_content = sorted(p for p, b in blobs.items() if needle in b)
        if not in_code and not in_content:
            silent.append(name)
        elif show_all:
            print(f'{name}: code {in_code[:4]}{" ..." if len(in_code) > 4 else ""}; content {in_content[:4]}{" ..." if len(in_content) > 4 else ""}')
    for name in silent:
        print(f'UNREFERENCED {name}')
    print(f'{len(silent)} of {len(names)} sounds in /Game/Audio/SFX have no reference from code or content')
    return silent


if __name__ == '__main__':
    audit('--all' in sys.argv)
