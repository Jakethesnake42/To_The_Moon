"""Samples the departure board shots (board_shots.sh): the flip cards' grey and the text's grey on the front.

Finds the board's three card rows as the band of dark green-grey cards (G a little above R and B, value 15-90) around the
middle of the image, takes the median of those card pixels as the card grey. Letter pixels: warm (R >= B), brighter than
the cards by 40, with card pixels within 14 px both left and right of them on the same line (so they sit on the cards,
not the sky, the hull or a name tag beside the board); the median of the brightest half of them is the text grey. Grey = 0.299 R + 0.587 G + 0.114 B. Prints one line per shot with the box,
both greys, their difference and the text's RGB. Pillow only.

  python Tools/Tests/passengers/board_sample.py <png>...
"""
import sys
from PIL import Image


def _grey(p):
    return 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]


def sample(path):
    im = Image.open(path).convert('RGB')
    w, h = im.size
    px = im.load()
    # card pixels: dark, slightly green, in the middle 80 % of the width
    cols, rows, cards = [], [], []
    for y in range(0, h, 2):
        for x in range(int(w * 0.1), int(w * 0.9), 2):
            r, g, b = px[x, y]
            v = _grey((r, g, b))
            if 15 <= v <= 90 and g >= r + 4 and g >= b - 2 and abs(r - b) < 25:
                cols.append(x)
                rows.append(y)
                cards.append(v)
    if len(cards) < 200:
        return f'{path}: no card band found ({len(cards)} card pixels)'
    cols.sort()
    rows.sort()
    x0, x1 = cols[len(cols) // 20], cols[-len(cols) // 20 - 1]
    y0, y1 = rows[len(rows) // 20], rows[-len(rows) // 20 - 1]
    cards.sort()
    card = cards[len(cards) // 2]
    def is_card(x, y):
        r, g, b = px[x, y]
        v = _grey((r, g, b))
        return 15 <= v <= 90 and g >= r + 4 and g >= b - 2 and abs(r - b) < 25
    reach = 14
    letters = []
    for y in range(y0, y1 + 1):
        row = [is_card(x, y) for x in range(x0, x1 + 1)]
        for i in range(len(row)):
            p = px[x0 + i, y]
            if row[i] or p[0] < p[2] or _grey(p) < card + 40:
                continue
            if any(row[max(0, i - reach):i]) and any(row[i + 1:i + 1 + reach]):
                letters.append(p)
    if not letters:
        return f'{path}: cards grey {card:.0f}, no letter pixels on the cards'
    letters.sort(key=_grey)
    top = letters[len(letters) // 2:]
    rgb = top[len(top) // 2]
    text = _grey(rgb)
    return (f'{path.replace(chr(92), "/").split("/")[-1]}: board box x {x0}-{x1} y {y0}-{y1}; cards grey {card:.0f}, '
            f'text grey {text:.0f} (RGB {rgb}; {len(letters)} letter px), text - cards {text - card:+.0f}')


if __name__ == '__main__':
    for p in sys.argv[1:]:
        try:
            print(sample(p))
        except Exception as e:  # a missing shot
            print(f'{p}: {e}')
