"""Synthetic adapter checks; no proprietary shader fixtures."""
import unittest
from generate_character_shader import adapt, make_bank, program_id, HEADER


class CharacterAdapterTests(unittest.TestCase):
    def test_equation_roundtrip(self):
        source = '''void main()
{
    precise vec4 r = xe_uniform_float_constants.float_constants[0];
    r += xe_in_interpolator_0;
    xe_out_fragment_data_0 = r;
    uint test = bitfieldExtract(xe_uniform_system_constants.flags, int(16u), int(3u));
}
'''
        meta = {'textures': [], 'float_constants': [{'packed': 0, 'guest': 2, 'name': 'input'}]}
        _, body, proof = adapt('synthetic', meta, source)
        self.assertTrue(proof['equation_roundtrip_exact'])
        self.assertIn('precise vec4 r = c[0];', body)
        self.assertIn('r += inputs[0];', body)
        with self.assertRaises(ValueError):
            adapt('synthetic', meta, source.replace('    precise', '    c = 1;\n    precise'))
        with self.assertRaises(ValueError):
            adapt('synthetic', meta, source.replace('int(16u)', 'int(17u)'))

    def test_skatepark_program_reads_the_default_bank(self):
        # A `skatepark` program (research/SHADOWS.md 10): shared inputs come from the `default` program's registers by name, the
        # park inputs from the frame, and the projected lightmap's fetch takes the V-flip bridge (roundtrip still exact).
        source = '''void main()
{
    precise vec4 r = xe_uniform_float_constants.float_constants[0] + xe_uniform_float_constants.float_constants[1];
    r += textureLod(sampler2DArray(xe_texture1_2d_u, xe_sampler1_fff), vec3(r.xy, 0.0), 0.0);
    xe_out_fragment_data_0 = r;
    uint test = bitfieldExtract(xe_uniform_system_constants.flags, int(16u), int(3u));
}
'''
        meta = {'textures': [{'fetch': 1, 'name': 'skateparkProjectedLightmap'}],
                'float_constants': [{'packed': 0, 'guest': 9, 'name': 'm_params[0]'},
                                    {'packed': 1, 'guest': 0, 'name': 'g_skateparkProjectedTransform[0]'}]}
        bank = {'float_constants': [{'packed': 0, 'guest': 5, 'name': 'm_params[0]'}]}
        _, body, proof = adapt('synthetic_skateparkPS', meta, source, bank_meta=bank)
        self.assertTrue(proof['equation_roundtrip_exact'])
        self.assertIn('c[0]=s3_native_constant(profile, 5);', body)
        self.assertIn('c[1]=s3_frame.park_projected[0];', body)
        self.assertIn('s3_projected_lod(sampler2D(xe_texture1_2d_u,', body)
        self.assertIn('#define xe_sampler1_fff samplers[1]', body)
        with self.assertRaisesRegex(ValueError, 'no register'):
            adapt('synthetic_skateparkPS', meta, source, bank_meta={'float_constants': []})

    def test_dye_register_dispatch(self):
        # ==== performance mode ==== the plain path's characters read each program's i_modulateColor1 register (map.frag)
        import json, tempfile
        from pathlib import Path
        from generate_character_shader import program_include
        source = '''void main()
{
    precise vec4 r = xe_uniform_float_constants.float_constants[0];
    xe_out_fragment_data_0 = r;
    uint test = bitfieldExtract(xe_uniform_system_constants.flags, int(16u), int(3u));
}
'''
        with tempfile.TemporaryDirectory() as d:
            for name, constants in (('dyed_defaultPS', [{'packed': 0, 'guest': 23, 'name': 'i_modulateColor1'}]),
                                    ('plain_defaultPS', [{'packed': 0, 'guest': 4, 'name': 'input'}])):
                (Path(d) / (name + '.bindings.json')).write_text(json.dumps({'textures': [], 'float_constants': constants}))
                (Path(d) / (name + '.glsl')).write_text(source)
            text, _, _ = program_include(Path(d), ['dyed_defaultPS', 'plain_defaultPS'])
        self.assertIn('#define SKATE3_NATIVE_DYE 1', text)
        self.assertIn(f'case {program_id("dyed_defaultPS")}u:return 23;', text)
        self.assertNotIn(f'case {program_id("plain_defaultPS")}u:return 4;', text)

    def test_diffuse_fetch_takes_the_tint_bridge(self):
        # ==== hex colours ==== the diffuse map's fetch goes through s3_diffuse_grad (map.frag: times the host whole-item tint);
        # another map's does not, and the equation body still round-trips exactly.
        source = '''void main()
{
    precise vec4 r = xe_uniform_float_constants.float_constants[0];
    r += textureGrad(sampler2DArray(xe_texture3_2d_u, xe_sampler3_fff), vec3(r.xy, 0.0), r.xy, r.zw);
    r += textureGrad(sampler2DArray(xe_texture4_2d_u, xe_sampler4_fff), vec3(r.xy, 0.0), r.xy, r.zw);
    xe_out_fragment_data_0 = r;
    uint test = bitfieldExtract(xe_uniform_system_constants.flags, int(16u), int(3u));
}
'''
        meta = {'textures': [{'fetch': 3, 'name': 'i_diffuse'}, {'fetch': 4, 'name': 'i_normal'}],
                'float_constants': [{'packed': 0, 'guest': 9, 'name': 'm_params[0]'}]}
        _, body, proof = adapt('synthetic', meta, source)
        self.assertTrue(proof['equation_roundtrip_exact'])
        self.assertIn('s3_diffuse_grad(sampler2D(xe_texture3_2d_u,', body)
        self.assertIn('s3_texture_grad(sampler2D(xe_texture4_2d_u,', body)

    def test_decal_fetch_takes_the_tattoo_bridge(self):
        # ==== tattoos ==== the i_decal fetch goes through s3_decal_grad (map.frag: the part's other tattoos under the stamp sheet);
        # the equation body still round-trips exactly.
        source = '''void main()
{
    precise vec4 r = xe_uniform_float_constants.float_constants[0];
    r += textureGrad(sampler2DArray(xe_texture6_2d_u, xe_sampler6_fff), vec3(r.xy, 0.0), r.xy, r.zw);
    r += textureGrad(sampler2DArray(xe_texture6_2d_s, xe_sampler6_fff), vec3(r.xy, 0.0), r.xy, r.zw);
    xe_out_fragment_data_0 = r;
    uint test = bitfieldExtract(xe_uniform_system_constants.flags, int(16u), int(3u));
}
'''
        meta = {'textures': [{'fetch': 6, 'name': 'i_decal'}],
                'float_constants': [{'packed': 0, 'guest': 9, 'name': 'm_params[0]'}]}
        _, body, proof = adapt('synthetic', meta, source)
        self.assertTrue(proof['equation_roundtrip_exact'])
        self.assertIn('s3_decal_grad(sampler2D(xe_texture6_2d_u,', body)
        self.assertIn('s3_decal_grad(sampler2D(xe_texture6_2d_s,', body)

    def test_banks_preserve_inputs_and_require_maps(self):
        data = {'g_charattributes_default': {'rows': []}, 'default_sh': {'rows': []},
                'authored_sun': {'normalized_direction': [0,1,0], 'native_sky_environment':
                                {'fog_frame': {'ramp': [1,2,3,4], 'colour': [5,6,7,8]}}}}
        material = {'slot': 'synthetic', 'decoded_textures_rgba': {}}
        meta = {'textures': [{'name': 'i_normal'}], 'constants': []}
        with self.assertRaisesRegex(ValueError, 'Missing native texture'):
            make_bank(material, data, meta, 1)
        material['decoded_textures_rgba']['normal'] = {}
        words = make_bank(material, data, meta, program_id('synthetic'))
        self.assertEqual(len(words), 1064)
        self.assertEqual(words[8], 0x53334e31)
        self.assertEqual(words[10], 2)
        self.assertEqual(words[11], 0)
        meta['program']='cac_hair_defaultPS'
        self.assertEqual(make_bank(material, data, meta, program_id('synthetic'))[11],1)
        self.assertEqual(words[HEADER], 0x7fc00000)
        self.assertEqual(words[1056], 0x3f800000)
        self.assertNotEqual(program_id('synthetic'), program_id('other'))
        self.assertEqual(program_id('synthetic'), program_id('synthetic'))
        meta['constants'] = [{'set': 2, 'name': 'unknown_native_input', 'index': 0, 'count': 1}]
        with self.assertRaisesRegex(ValueError, 'Unbound native float input'):
            make_bank(material, data, meta, 1)


if __name__ == '__main__':
    unittest.main()
