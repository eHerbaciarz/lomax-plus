#!/usr/bin/env python3
# Generuje shadery: SPIR-V (Vulkan) i GLSL 1.20 (OpenGL) ze wspolnego pliku shader_core.glsl
import subprocess, struct, os
import os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'src') + os.sep
D = os.path.join(ROOT, 'build') + os.sep
os.makedirs(D + 'shaders', exist_ok=True)
core = open(SRC + 'shader_core.glsl').read()
vk_vert = '''#version 450
layout(push_constant) uniform PC { vec4 src; vec4 dst; } pc;
layout(location = 0) out vec2 v_uv;
void main() {
    vec2 p = vec2((gl_VertexIndex & 1) != 0 ? 1.0 : 0.0, (gl_VertexIndex & 2) != 0 ? 1.0 : 0.0);
    v_uv = p * pc.src.xy / pc.src.zw;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
'''
vk_frag = '''#version 450
layout(push_constant) uniform PC { vec4 src; vec4 dst; } pc;
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 o_col;
#define SRC pc.src
#define DST pc.dst
#define TEX(c) texture(tex, c)
#define FRAGX gl_FragCoord.x
''' + core + '''
void main() { o_col = vec4(shade(v_uv), 1.0); }
'''
gl_vert = '''#version 120
varying vec2 v_uv;
void main() { v_uv = gl_MultiTexCoord0.xy; gl_Position = gl_Vertex; }
'''
gl_frag = '''#version 120
uniform vec4 SRC;
uniform vec4 DST;
uniform sampler2D tex;
varying vec2 v_uv;
#define TEX(c) texture2D(tex, c)
#define FRAGX gl_FragCoord.x
''' + core + '''
void main() { gl_FragColor = vec4(shade(v_uv), 1.0); }
'''
out = ['/* generowane przez gen_shaders.py z shader_core.glsl */']
for name, src, stage in (('vk_vert', vk_vert, 'vert'), ('vk_frag', vk_frag, 'frag')):
    fn = D + 'shaders/' + name + '.' + stage
    open(fn, 'w').write(src)
    subprocess.check_call(['glslangValidator', '-V', '-o', fn + '.spv', fn], stdout=subprocess.DEVNULL)
    b = open(fn + '.spv', 'rb').read()
    w = struct.unpack('<%dI' % (len(b) // 4), b)
    out.append('static const unsigned %s_spv[%d] = {%s};' % (name, len(w), ','.join('0x%x' % x for x in w)))
for name, src in (('gl_vert_src', gl_vert), ('gl_frag_src', gl_frag)):
    fn = D + 'shaders/' + name + ('.vert' if 'vert' in name else '.frag')
    open(fn, 'w').write(src)
    subprocess.check_call(['glslangValidator', fn], stdout=subprocess.DEVNULL)   # kontrola skladni
    lit = '"' + src.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n"\n"') + '"'
    out.append('static const char %s[] =\n%s;' % (name, lit))
open(D + 'shaders.h', 'w').write('\n'.join(out) + '\n')
print('shaders ok')
