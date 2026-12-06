#!/usr/bin/env python3
"""Assemble the single-file Shimmers web app (index.html at the repo root).

Inputs (all in web/): style.css, extra.css, body.html, app.js, worklet.js,
panel.jpg, shimmers.wasm.  Run:  python3 web/build.py
"""
import base64, json, os

HERE = os.path.dirname(os.path.abspath(__file__))
def read(name, mode='r'):
    with open(os.path.join(HERE, name), mode) as f:
        return f.read()

panel = 'data:image/jpeg;base64,' + base64.b64encode(read('panel.jpg', 'rb')).decode()
wasm = base64.b64encode(read('shimmers.wasm', 'rb')).decode()
style = read('style.css').replace('__PANEL__', panel) + read('extra.css') + read('neu.css')
app = (read('app.js')
       .replace("'__WASM__'", "'" + wasm + "'")
       .replace('__WORKLET__', json.dumps(read('worklet.js'))))

html = ('<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
        '<meta name="viewport" content="width=device-width, initial-scale=1">\n'
        '<title>Shimmers</title>\n<style>\n' + style + '\n</style>\n</head>\n<body>\n'
        + read('body.html') + '<script>\n' + app + '\n</script>\n</body>\n</html>\n')
out = os.path.join(HERE, '..', 'index.html')
with open(out, 'w') as f:
    f.write(html)
print('wrote', os.path.normpath(out), len(html), 'bytes')
