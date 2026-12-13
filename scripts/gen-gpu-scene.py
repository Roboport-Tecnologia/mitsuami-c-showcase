#!/usr/bin/env python3
# Writes src/pages/gpu_scene.h, the GPU surface page's shaders as C strings,
# from src/pages/gpu_scene.glsl (mitsuami's examples/gpu-surface/scene.wgsl
# in GLSL). Run it after changing the GLSL:
#
#   scripts/gen-gpu-scene.py src/pages/gpu_scene.glsl > src/pages/gpu_scene.h
import sys

src = open(sys.argv[1]).read().rstrip('\n').split('\n')
# Parts that break at blank lines once past 2500 bytes: C99 promises
# string literals of 4095 bytes.
chunks, cur, n = [], [], 0
for line in src:
    if line == '' and n > 2500:
        chunks.append(cur)
        cur, n = [], 0
    cur.append(line)
    n += len(line) + 1
chunks.append(cur)


def lit(line):
    s = line.replace('\\', '\\\\').replace('"', '\\"')
    return '"' + s + '\\n"'


out = ['''/* The GPU surface page's scene, in GLSL: mitsuami's examples/gpu-surface
   scene.wgsl, ported line for line. The fragment source is in parts, each
   short enough for any C99 compiler, for glShaderSource; the page puts a
   #version line, and TRAIL or SCENE, before them. Generated from
   gpu_scene.glsl by scripts/gen-gpu-scene.py: don't edit. */
#ifndef SHOWCASE_GPU_SCENE_H
#define SHOWCASE_GPU_SCENE_H

/* One triangle over the whole target. */
static const char gpu_scene_vertex[] =
    "void main() {\\n"
    "  int i = gl_VertexID;\\n"
    "  vec2 uv = vec2(float((i << 1) & 2), float(i & 2));\\n"
    "  gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);\\n"
    "}\\n";

static const char* const gpu_scene_fragment[] = {''']
for i, c in enumerate(chunks):
    for line in c:
        out.append('    ' + lit(line))
    out[-1] += ','
    if i + 1 < len(chunks):
        out.append('')
out += ['};', '', '#endif']
print('\n'.join(out))
