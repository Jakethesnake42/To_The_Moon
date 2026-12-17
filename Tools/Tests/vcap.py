"""Editor viewport capture to a PNG (no PIE): python vcap.py x y z pitch yaw out.png  (uses mcp_call.py)."""
import base64, json, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mcp_call as m
x, y, z, p, yw = map(float, sys.argv[1:6])
sid = m.session()
args = {'captureTransform': {'location': {'x': x, 'y': y, 'z': z}, 'rotation': {'pitch': p, 'yaw': yw, 'roll': 0},
                             'scale': {'x': 1, 'y': 1, 'z': 1}},
        'annotations': {'gridSpacing': 0, 'gridExtent': 0, 'gridHeight': 0, 'maxLabelDistance': 0,
                        'classFilter': {'refPath': ''}, 'maxLabels': 0}}
r = m.call(sid, 'EditorToolset.EditorAppToolset', 'CaptureViewport', args)
res = r['result']
txt = res['content'][0]['text'] if 'content' in res else json.dumps(res)
d = json.loads(txt)
d = d.get('returnValue', d)
open(sys.argv[6], 'wb').write(base64.b64decode(d['image']['data']))
print('saved', sys.argv[6])
