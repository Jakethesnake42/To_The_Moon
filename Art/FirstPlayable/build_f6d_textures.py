"""F6d textures (Docs/Art/EVA_Brief.md section 23): T_UI_HullCamLabels, the hull-camera monitor's channel names.

Run with any Python that has Pillow (no Blender needed):
  python Art/FirstPlayable/build_f6d_textures.py

Writes Textures/Icons/T_UI_HullCamLabels.png: 128 x 80 RGBA, five rows of 128 x 16 (row k = channel k: AUTO, 1 DOOR,
2 TAIL, 3 PORT, 4 STBD), Starlight (#FFF6D8) pixel capitals at 2x a 5 x 7 font (glyphs 10 x 14, advance 12), left
aligned 2 px in, 1 px down; everything else transparent (straight alpha, the Starlight colour kept under alpha 0 so a
filtered edge never goes dark). M_HullCamScreen picks the row with its Channel scalar: V = (Channel + v) / 5.
Import: sRGB on, filter Nearest, no mips (import_to_unreal.py --set F6d does this).
"""
import os
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, 'Textures', 'Icons', 'T_UI_HullCamLabels.png')
STARLIGHT = (0xFF, 0xF6, 0xD8)
LABELS = ['AUTO', '1 DOOR', '2 TAIL', '3 PORT', '4 STBD']
ROW, W, SCALE, ADV = 16, 128, 2, 12

FONT = {
    'A': ['.###.', '#...#', '#...#', '#####', '#...#', '#...#', '#...#'],
    'U': ['#...#', '#...#', '#...#', '#...#', '#...#', '#...#', '.###.'],
    'T': ['#####', '..#..', '..#..', '..#..', '..#..', '..#..', '..#..'],
    'O': ['.###.', '#...#', '#...#', '#...#', '#...#', '#...#', '.###.'],
    'D': ['####.', '#...#', '#...#', '#...#', '#...#', '#...#', '####.'],
    'R': ['####.', '#...#', '#...#', '####.', '#.#..', '#..#.', '#...#'],
    'I': ['.###.', '..#..', '..#..', '..#..', '..#..', '..#..', '.###.'],
    'L': ['#....', '#....', '#....', '#....', '#....', '#....', '#####'],
    'P': ['####.', '#...#', '#...#', '####.', '#....', '#....', '#....'],
    'S': ['.####', '#....', '#....', '.###.', '....#', '....#', '####.'],
    'B': ['####.', '#...#', '#...#', '####.', '#...#', '#...#', '####.'],
    '1': ['..#..', '.##..', '..#..', '..#..', '..#..', '..#..', '.###.'],
    '2': ['.###.', '#...#', '....#', '...#.', '..#..', '.#...', '#####'],
    '3': ['####.', '....#', '....#', '.###.', '....#', '....#', '####.'],
    '4': ['...#.', '..##.', '.#.#.', '#..#.', '#####', '...#.', '...#.'],
    ' ': ['.....'] * 7,
}


def main():
    img = Image.new('RGBA', (W, ROW * len(LABELS)), STARLIGHT + (0,))
    px = img.load()
    for row, s in enumerate(LABELS):
        x0, y0 = 2, row * ROW + 1
        assert x0 + ADV * len(s) - 2 <= W, s
        for k, ch in enumerate(s):
            for gy, line in enumerate(FONT[ch]):
                for gx, c in enumerate(line):
                    if c != '#':
                        continue
                    for dy in range(SCALE):
                        for dx in range(SCALE):
                            px[x0 + k * ADV + gx * SCALE + dx, y0 + gy * SCALE + dy] = STARLIGHT + (255,)
        print(f'HULLCAM LABEL row {row}: {s!r}, {ADV * len(s) - 2} px wide of {W}')
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    img.save(OUT)
    print('written', OUT, img.size)


if __name__ == '__main__':
    main()
