// ==== skate 1 programs ==== (research/SHADER_LEAN.md 20) One line a wired Skate 1 pixel program:
//   SKATE1_PROGRAM(pixel program stem, vertex program, layout, "its material constants", "its textures")
// - the constants are the material's attribute fields of the same name (class material_model), in bank slot order: the i-th goes to
//   bank word kSkate1Slots[i] (retail_world.cpp; SKATE1_SLOTS in tools/generate_world_shader.py);
// - the textures are the ones it samples besides lightmap, lightmapLUTTexture and shadowTexture_CSM0;
// - the layout is map.frag's interpolator layout of that vertex program (20 vtx_uv_lm_pos, 21 vtx_n_uv_lm_pos, 22 vtx_tbn_uv_lm / decal, 23 vtx_decal_tbn, 24 vtx_decal, 25 incandescent / vtx_uv_lm / the uv + fog ones below, 26 diffusezclip). A vertex program
//   name ending in * stands for every vertex program that starts so.
// Read by viewer/src/retail_world.cpp apply_skate1_programs (the bank rows) and by tools/generate_world_shader.py, which checks every
// line against the translated program's own constants and textures: a wrong line fails the build.
SKATE1_PROGRAM(lightmap, vtx_uv_lm_pos, 20, "fog_near_taper_max fog_colour shadow_bias ambient_color diffuse_scale exposure palette shadow_color", "diffuse")
SKATE1_PROGRAM(transparentlightmap, vtx_uv_lm_pos, 20, "fog_near_taper_max fog_colour shadow_bias ambient_color diffuse_scale exposure palette shadow_color", "diffuse transparent")
SKATE1_PROGRAM(layeredlightmap, vtx_uv_lm_pos, 20, "fog_near_taper_max fog_colour shadow_bias ambient_color diffuse_scale exposure shadow_color", "diffuse diffuse2")
SKATE1_PROGRAM(diffuseanimmap, vtx_uv_lm_pos, 20, "waterspeed ambient_color palette", "diffuse")
SKATE1_PROGRAM(environmentsimplemap, vtx_n_uv_lm_pos, 21, "ambient_color shadow_bias spec_tint spec_power diffuse_scale fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax fresnel_exponent shadow_color", "environment diffuse specular")
SKATE1_PROGRAM(specmap, vtx_n_uv_lm_pos, 21, "ambient_color shadow_bias spec_tint spec_power diffuse_scale fog_near_taper_max fog_colour exposure spec_multiplier spec_shadow_mintapermax palette shadow_color", "diffuse specular")
SKATE1_PROGRAM(spectransmap, vtx_n_uv_lm_pos, 21, "ambient_color shadow_bias spec_tint spec_power diffuse_scale fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax shadow_color", "diffuse specular")
// the tangent frame programs (the district reader keeps a Skate 1 mesh's TANGENT / BINORMAL: assets/src/world_district.cpp)
SKATE1_PROGRAM(specnormalmap, vtx_tbn_uv_lm, 22, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax palette shadow_color", "diffuse normal specular")
SKATE1_PROGRAM(environmentmap, vtx_tbn_uv_lm, 22, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax palette fresnel_exponent shadow_color", "environment diffuse normal specular")
SKATE1_PROGRAM(d3s1n2uv3, vtx_tbn_uv_lm, 22, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax palette shadow_color normal_map_multiplier", "diffuse normal detail specular")
SKATE1_PROGRAM(detaillightmap, vtx_tbn_uv_lm, 22, "normal_map_brightness fog_near_taper_max shadow_bias ambient_color diffuse_scale fog_colour exposure palette shadow_color normal_map_multiplier", "diffuse detail")
SKATE1_PROGRAM(detailspeclightmap, vtx_tbn_uv_lm, 22, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax palette shadow_color normal_map_multiplier", "diffuse detail specular")
SKATE1_PROGRAM(groundlayereddiffuse, vtx_tbn_uv_lm, 22, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax palette shadow_color normal_map_multiplier", "diffuse diffuse2 normal detail specular")
SKATE1_PROGRAM(detailnormallightmap, vtx_tbn_uv_lm, 22, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure palette shadow_color normal_map_multiplier", "diffuse normal specular")
SKATE1_PROGRAM(terrain, vtx_tbn_uv_lm, 22, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax shadow_color normal_map_multiplier transition", "diffuse diffuse2 normal normal2 specular")
SKATE1_PROGRAM(environmenttransmap, vtx_tbn_uv_lm, 22, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax palette fresnel_exponent shadow_color", "environment diffuse normal specular transparent")
SKATE1_PROGRAM(specnormaltransmap, vtx_tbn_uv_lm, 22, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax shadow_color", "diffuse normal specular")
// decal.vsh gives vtx_tbn_uv_lm's outputs (with its own depth pull: the port's Skate 1 decal pull, visual_map skate1_decal);
// the decal family's vertex programs add the decal uv (TEXCOORD2 of the mesh)
SKATE1_PROGRAM(decal, decal, 22, "ambient_color shadow_bias spec_tint spec_power diffuse_scale fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax shadow_color", "diffuse specular")
SKATE1_PROGRAM(decalground, vtx_decal_tbn, 23, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax palette shadow_color normal_map_multiplier", "diffuse normal detail decal specular")
SKATE1_PROGRAM(decalspec, vtx_decal_tbn, 23, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax palette shadow_color", "diffuse normal decal specular")
SKATE1_PROGRAM(decalterrain, vtx_decal_tbn, 23, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax shadow_color normal_map_multiplier transition", "diffuse diffuse2 normal normal2 specular decal")
SKATE1_PROGRAM(decalenvironmentmap, vtx_decal_tbn, 23, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax palette fresnel_exponent shadow_color", "environment diffuse normal specular decal")
SKATE1_PROGRAM(decalgroundlayereddiffuse, vtx_decal_tbn, 23, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax palette shadow_color normal_map_multiplier", "diffuse diffuse2 normal detail decal specular")
SKATE1_PROGRAM(decaldetailspeclightmap, vtx_decal_tbn, 23, "ambient_color shadow_bias spec_tint spec_power diffuse_scale normal_map_brightness fog_near_taper_max fog_colour exposure spec_multiplier spec_tint_sheen spec_shadow_mintapermax palette shadow_color normal_map_multiplier", "diffuse decal detail specular")
SKATE1_PROGRAM(decallightmap, vtx_decal, 24, "fog_near_taper_max fog_colour shadow_bias ambient_color diffuse_scale exposure palette shadow_color", "diffuse decal")
SKATE1_PROGRAM(incandescent, incandescent, 25, "fake_bloom_color_dot fog_near_taper_max fog_colour exposure", "diffuse")
// tree.psh shades by matV's z column (the generator's SKATE1_ENGINE: map.frag s1_world_view_row)
SKATE1_PROGRAM(tree, vtx_uv_lm, 25, "fog_colour exposure diffuse_scale fog_near_taper_max palette Tree_Sunlight_Direction Tree_Sunlight_Mid_Range", "diffuse")
// uv + fog only (layout 25). diffuse / lightcone: their shadow lookup is at the world's origin ("NO VPOS" in the source).
// trafficlightmaterial: its two vertex programs pick the lit or unlit uv by the lights' state; HOST: no traffic, unlit.
// glare: no fog, no exposure; its vertex program's camera-facing card is map.vert's (bank word 30 = 1). lightcone: its
// vertex program turns the cone about its own origin toward the camera; HOST: drawn as placed.
SKATE1_PROGRAM(diffuse, diffuse, 25, "exposure shadow_color shadow_bias ambient_color fog_near_taper_max fog_colour", "diffuse")
SKATE1_PROGRAM(lightcone, lightcone, 25, "exposure shadow_color shadow_bias ambient_color fog_near_taper_max fog_colour", "diffuse")
SKATE1_PROGRAM(trafficlightmaterial, trafficlightmaterial_*, 25, "fog_near_taper_max fog_colour exposure", "diffuse")
SKATE1_PROGRAM(glare, glare, 25, "ambient_color", "diffuse")
// the far city (DIST_ProxyWorld): position, uv + lightmap uv, fog; its proxyClipXZ rectangle is the reader's cut by cell
SKATE1_PROGRAM(diffusezclip, diffusezclip, 26, "fog_near_taper_max fog_colour ambient_color diffuse_scale exposure", "diffuse")
