"""Minimal client for the Unreal Editor MCP server (streamable HTTP on 127.0.0.1:8000/mcp).

usage:
  python ue_mcp.py list                              -> list_toolsets
  python ue_mcp.py describe <Toolset>                -> describe_toolset
  python ue_mcp.py call <Toolset> <tool> '<json>'    -> call_tool
  python ue_mcp.py call <Toolset> <tool> @args.json  -> arguments read from a file
"""
import base64
import json
import os
import sys
import tempfile
import urllib.request

URL = 'http://127.0.0.1:8000/mcp'
SESSION_FILE = os.path.join(tempfile.gettempdir(), 'ue_mcp_session.txt')


def post(payload, session=None):
    headers = {'Content-Type': 'application/json', 'Accept': 'application/json, text/event-stream'}
    if session:
        headers['Mcp-Session-Id'] = session
    req = urllib.request.Request(URL, json.dumps(payload).encode(), headers)
    with urllib.request.urlopen(req, timeout=900) as r:
        sid = r.headers.get('Mcp-Session-Id')
        body = r.read().decode('utf-8', 'replace')
    if body.lstrip().startswith('event:') or body.lstrip().startswith('data:'):
        datas = [l[5:].strip() for l in body.splitlines() if l.startswith('data:')]
        body = datas[-1] if datas else '{}'
    return sid, (json.loads(body) if body.strip() else {})


def session():
    if os.path.exists(SESSION_FILE):
        return open(SESSION_FILE).read().strip()
    sid, _ = post({'jsonrpc': '2.0', 'id': 1, 'method': 'initialize', 'params': {
        'protocolVersion': '2025-06-18', 'capabilities': {}, 'clientInfo': {'name': 'spiderbench-cli', 'version': '1'}}})
    post({'jsonrpc': '2.0', 'method': 'notifications/initialized'}, sid)
    open(SESSION_FILE, 'w').write(sid or '')
    return sid


def tool(name, args):
    for attempt in range(2):
        sid = session()
        try:
            _, res = post({'jsonrpc': '2.0', 'id': 2, 'method': 'tools/call', 'params': {'name': name, 'arguments': args}}, sid)
        except urllib.error.HTTPError as e:
            if attempt == 0 and e.code in (400, 404):
                os.remove(SESSION_FILE)
                continue
            raise
        if 'error' in res and attempt == 0 and 'session' in json.dumps(res['error']).lower():
            os.remove(SESSION_FILE)
            continue
        return res


def main():
    cmd = sys.argv[1]
    if cmd == 'list':
        res = tool('list_toolsets', {})
    elif cmd == 'describe':
        res = tool('describe_toolset', {'toolset_name': sys.argv[2]})
    else:
        raw = sys.argv[4] if len(sys.argv) > 4 else '{}'
        args = json.load(open(raw[1:])) if raw.startswith('@') else json.loads(raw)
        res = tool('call_tool', {'toolset_name': sys.argv[2], 'tool_name': sys.argv[3], 'arguments': args})
    img_out = os.environ.get('UE_MCP_IMAGE')   # save a returned screenshot here instead of printing base64
    for c in res.get('result', {}).get('content', []):
        if c.get('type') == 'image' and img_out:
            open(img_out, 'wb').write(base64.b64decode(c['data']))
            print('image saved', img_out)
            continue
        text = c.get('text', '')
        try:
            rv = json.loads(text).get('returnValue', {})
            data = (rv.get('image', {}).get('data') or rv.get('data')) if isinstance(rv, dict) else None
        except (ValueError, AttributeError):
            data = None
        if data and img_out:
            open(img_out, 'wb').write(base64.b64decode(data))
            (rv['image'] if 'image' in rv else rv)['data'] = '<saved to %s>' % img_out
            print('image saved', img_out, json.dumps(rv)[:400])
            continue
        print(text or c)
    if 'error' in res:
        print('ERROR', json.dumps(res['error']))
    if res.get('result', {}).get('isError'):
        print('(isError)')


if __name__ == '__main__':
    main()
