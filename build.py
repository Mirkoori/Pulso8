#!/usr/bin/env python3
"""Compila il motore in WebAssembly e genera dist/PULSO-8.html (usato anche dal plugin)."""
import base64, subprocess, pathlib
r = pathlib.Path(__file__).parent
(r/'dist').mkdir(exist_ok=True)
subprocess.run("clang++ --target=wasm32 -O3 -nostdlib -fno-builtin -fno-exceptions -fno-rtti -msimd128 -ffast-math -Wl,--no-entry -Wl,--export-memory -o dist/engine.wasm web/wasm.cpp", shell=True, check=True, cwd=r)
html = (r/'web/index.html').read_text(encoding='utf-8')
html = html.replace('__WASM__', base64.b64encode((r/'dist/engine.wasm').read_bytes()).decode())
html = html.replace('/*__APP__*/', (r/'web/app.js').read_text(encoding='utf-8'))
html = html.replace('<script>\nconst WASM', '<script type="text/worklet" id="worklet-src">\n' + (r/'web/worklet.js').read_text(encoding='utf-8') + '</script>\n<script>\nconst WASM')
(r/'dist/PULSO-8.html').write_text(html, encoding='utf-8-sig')
