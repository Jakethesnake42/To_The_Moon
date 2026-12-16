# Decode an unreal-mcp CaptureViewport result (JSON with base64 PNG) to a PNG; optional max width for a preview copy.
import sys, json, base64, re
src, dst = sys.argv[1], sys.argv[2]
t = open(src, encoding='utf-8').read()
try:
    d = json.loads(t)
    if isinstance(d, list): d = json.loads(d[0]['text'])
    img = d['returnValue']['image']['data']
except Exception:
    img = re.search(r'"data"\s*:\s*"([A-Za-z0-9+/=]+)"', t).group(1)
open(dst, 'wb').write(base64.b64decode(img))
if len(sys.argv) > 3:
    from PIL import Image
    im = Image.open(dst); w = int(sys.argv[3])
    if im.width > w: im = im.resize((w, int(im.height * w / im.width)))
    im.save(sys.argv[4] if len(sys.argv) > 4 else dst)
print('ok', dst)
