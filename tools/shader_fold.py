#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Folds the translator's fetch-constant cases out of one translated program (HOST; research/SHADER_LEAN.md).

The translated programs read the console's texture fetch constants (`fetch`) and sign words (`signs`) for every texture
fetch: sign mode per channel, exponent bias, LOD bias. The port fills only each texture's size; every other word is zero.
glslc -O (spirv-opt) keeps all of it: it does not fold bitfieldExtract of a constant, nor a `precise` operation on
constants. fold() names the size words, writes the zero words as literals and evaluates the declarations that are then
constant, so the dead sign / bias cases compile out. The values a pixel computes are unchanged: only expressions whose
operands are all constants are replaced, by their exact value.

  python -B tools/shader_fold.py     the self-check
"""
import collections
import math
import os
import re
import struct

_INIT = re.compile(r'uvec4 fetch\[48\];\s*uvec4 signs\[2\];\s*for\(int i=0;i<48;\+\+i\)fetch\[i\]=uvec4\(0\);\s*signs\[0\]=signs\[1\]=uvec4\(0\);')
_DECL = re.compile(r'^(\s*)(?:precise )?(float|int|uint|bool) (_\d+) = (.+);$')
_NAMES = {'float': float, 'int': int, 'uint': lambda v: int(v) & 0xffffffff, 'exp2': lambda v: 2.0 ** v, 'ldexp': math.ldexp,
          'true': True, 'false': False}


def _extract(value, offset, bits):
    if value != 0:
        raise ValueError('only the zero words are folded')
    return 0


def _constant(kind, expr):
    """The GLSL literal of a constant expression, or None."""
    py = re.sub(r'\b(\d+)u\b', r'\1', expr).replace('&&', ' and ').replace('||', ' or ')
    py = re.sub(r'!(?!=)', ' not ', py)
    if set(re.findall(r'[A-Za-z_]\w*', re.sub(r'\b\d+\.?\d*(e[-+]?\d+)?\b', '', py))) - set(_NAMES) - {'bitfieldExtract', 'and', 'or', 'not'}:
        return None
    try:
        value = eval(py.replace('true', 'True').replace('false', 'False'), {'__builtins__': {}}, {**_NAMES, 'bitfieldExtract': _extract})
    except (ValueError, ArithmeticError, TypeError, SyntaxError):
        return None
    if kind == 'bool':
        return 'true' if value else 'false'
    if kind == 'float':
        value = float(value)
        if not math.isfinite(value) or struct.unpack('f', struct.pack('f', value))[0] != value:
            return None  # not exact in a float: left for the GPU's own arithmetic
        return repr(value)
    return f'{int(value)}u' if kind == 'uint' else str(int(value))


def fold(code, switches=os.environ):
    """One program function's text (its setup and translated body) with the constant fetch words folded."""
    if switches.get('SKATE3_SHADER_FOLD') == '0':  # the translator's text as it was (A/B, picture checks)
        return code
    sizes = sorted(set(re.findall(r'fetch\[(\d+)\]\[(\d)\]=', code)), key=lambda s: (int(s[0]), int(s[1])))
    code, found = _INIT.subn(''.join(f'uint s3_fetch_{i}_{c};' for i, c in sizes), code)
    if found != 1:
        raise ValueError('fetch constant setup not recognised')
    code = re.sub(r'fetch\[(\d+)\]\[(\d)\]=', r's3_fetch_\1_\2=', code)
    code = re.sub(r'fetch\[(\d+)\]\.([xyzw])',
                  lambda m: f's3_fetch_{m[1]}_{"xyzw".index(m[2])}' if (m[1], str('xyzw'.index(m[2]))) in sizes else '0u', code)
    code = re.sub(r'signs\[[01]\]\.[xyzw]', '0u', code)
    if re.search(r'\b(fetch|signs)\b', code):
        raise ValueError('a fetch constant read this pass does not know')
    assigned = collections.Counter(re.findall(r'\b(_\d+)\s*[-+*/]?=(?!=)', code))
    known, out = {}, []
    for line in code.split('\n'):
        if known:
            line = re.sub(r'\b_\d+\b', lambda m: known.get(m[0], m[0]), line)
            line = re.sub(r' \* 1\.0(?=[;)])', '', line)  # x * 1.0 is x for every x
        m = _DECL.match(line)
        # an SSA temporary only: a variable assigned again later (a loop's) keeps its declaration
        if m and assigned[m[3]] == 1:
            literal = _constant(m[2], m[4])
            if literal is not None:
                known[m[3]] = literal
                continue
        out.append(line)
    code = '\n'.join(out)
    if switches.get('SKATE3_SHADER_LOOSE') == '1':  # EXPERIMENT (not exact): no `precise`, plain min / clamp
        code = re.sub(r'\bprecise ', '', code).replace('spvNMin(', 'min(').replace('spvNClamp(', 'clamp(').replace('spvNMax(', 'max(')
    return code


def _selfcheck():
    sample = '\n'.join([
        'uvec4 fetch[48];uvec4 signs[2];for(int i=0;i<48;++i)fetch[i]=uvec4(0);signs[0]=signs[1]=uvec4(0);',
        '{ivec2 size=textureSize(t,0);fetch[8][0]=(uint(size.x-1));}',
        '        precise float _185 = 0.00146484375 / float(bitfieldExtract(fetch[8].x, int(0u), int(13u)) + 1u);',
        '        uint _192 = bitfieldExtract(signs[0].y, int(8u), int(2u));',
        '        bool _193 = _192 == 1u;',
        '        int _202 = int(fetch[8].z);',
        '        precise float _207 = float(bitfieldExtract(_202, int(12u), int(10u))) * 0.03125;',
        '        float _208 = exp2(_207);',
        '        precise vec2 _212 = dFdxCoarse(_209) * _208;',
        '        if (!(_193 && _196))',
        '        switch (_192)',
        '        float _293 = ldexp(1.0, bitfieldExtract(_202, int(13u), int(6u)));',
        '        precise float _294 = _265 * _293;',
        '        float _300 = 0.0;',
        '        _300 = _294;',
        '        precise float _301 = _300 * 0.1;',
    ])
    want = '\n'.join([
        'uint s3_fetch_8_0;',
        '{ivec2 size=textureSize(t,0);s3_fetch_8_0=(uint(size.x-1));}',
        '        precise float _185 = 0.00146484375 / float(bitfieldExtract(s3_fetch_8_0, int(0u), int(13u)) + 1u);',
        '        precise vec2 _212 = dFdxCoarse(_209);',
        '        if (!(false && _196))',
        '        switch (0u)',
        '        precise float _294 = _265;',
        '        float _300 = 0.0;',
        '        _300 = _294;',
        '        precise float _301 = _300 * 0.1;',
    ])
    got = fold(sample, {})
    assert got == want, got
    assert _constant('float', '0.1 * 3.0') is None and _constant('uint', 'bitfieldExtract(4u, int(0u), int(2u))') is None
    for bad in ('uvec4 fetch[48];', sample + '\nuint x = fetch[3].w + signs[1].x + fetch[2];'):
        try:
            fold(bad, {})
        except ValueError:
            continue
        raise AssertionError('unknown fetch use accepted')


_selfcheck()
if __name__ == '__main__':
    print('shader_fold self-check ok')
