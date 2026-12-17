"""Call the editor's unreal-mcp server from the shell (local HTTP, http://127.0.0.1:8000/mcp).
  python mcp_call.py script <file.py>            run a file through ProgrammaticToolset.execute_tool_script
  python mcp_call.py tool <toolset> <tool> <json>  call one toolset tool
Saves pasting long Niagara/ProgrammaticToolset scripts into a chat tool call (editor-operator)."""
import json, sys, urllib.request

URL = 'http://127.0.0.1:8000/mcp'


def post(body, sid=None):
    h = {'Content-Type': 'application/json', 'Accept': 'application/json, text/event-stream'}
    if sid:
        h['Mcp-Session-Id'] = sid
    req = urllib.request.Request(URL, data=json.dumps(body).encode(), headers=h)
    with urllib.request.urlopen(req, timeout=900) as r:
        sid = r.headers.get('Mcp-Session-Id') or sid
        txt = r.read().decode('utf-8', 'replace')
    if txt.startswith('event:') or '\ndata:' in txt or txt.startswith('data:'):
        datas = [l[5:].strip() for l in txt.splitlines() if l.startswith('data:')]
        txt = datas[-1] if datas else ''
    return (json.loads(txt) if txt.strip() else None), sid


def session():
    r, sid = post({'jsonrpc': '2.0', 'id': 1, 'method': 'initialize', 'params': {
        'protocolVersion': '2025-03-26', 'capabilities': {}, 'clientInfo': {'name': 'ttm-shell', 'version': '1'}}})
    post({'jsonrpc': '2.0', 'method': 'notifications/initialized'}, sid)
    return sid


def call(sid, toolset, tool, args):
    r, _ = post({'jsonrpc': '2.0', 'id': 2, 'method': 'tools/call', 'params': {
        'name': 'call_tool', 'arguments': {'toolset_name': toolset, 'tool_name': tool, 'arguments': args}}}, sid)
    return r


if __name__ == '__main__':
    sid = session()
    if sys.argv[1] == 'script':
        r = call(sid, 'editor_toolset.toolsets.programmatic.ProgrammaticToolset', 'execute_tool_script',
                 {'script': open(sys.argv[2], encoding='utf-8').read()})
    else:
        r = call(sid, sys.argv[2], sys.argv[3], json.loads(sys.argv[4]))
    res = r.get('result', r) if r else r
    if isinstance(res, dict) and 'content' in res:
        for c in res['content']:
            print(c.get('text', c))
    else:
        print(json.dumps(res)[:20000])
