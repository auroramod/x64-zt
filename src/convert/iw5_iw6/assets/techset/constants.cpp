#include <std_include.hpp>
#include "constants.hpp"

#include <utils/cryptography.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		namespace
		{
			const std::unordered_map<std::uint32_t, std::uint32_t> code_constants =
			{
				{zonetool::iw5::CONST_SRC_CODE_LIGHT_POSITION, zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION},
				{zonetool::iw5::CONST_SRC_CODE_LIGHT_DIFFUSE, zonetool::iw6::CONST_SRC_CODE_LIGHT_DIFFUSE},
				{zonetool::iw5::CONST_SRC_CODE_LIGHT_SPECULAR, zonetool::iw6::CONST_SRC_CODE_LIGHT_SPECULAR},
				{zonetool::iw5::CONST_SRC_CODE_LIGHT_SPOTDIR, zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTDIR},
				{zonetool::iw5::CONST_SRC_CODE_LIGHT_SPOTFACTORS, zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTFACTORS},
				{zonetool::iw5::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT, zonetool::iw6::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT},
				{zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_COLOR, zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_COLOR},
				{zonetool::iw5::CONST_SRC_CODE_GAMETIME, zonetool::iw6::CONST_SRC_CODE_GAMETIME},
				{zonetool::iw5::CONST_SRC_CODE_RENDER_TARGET_SIZE, zonetool::iw6::CONST_SRC_CODE_RENDER_TARGET_SIZE},
				{zonetool::iw5::CONST_SRC_CODE_SHADOWMAP_SWITCH_PARTITION, zonetool::iw6::CONST_SRC_CODE_SHADOWMAP_SWITCH_PARTITION},
				{zonetool::iw5::CONST_SRC_CODE_SHADOWMAP_SCALE, zonetool::iw6::CONST_SRC_CODE_SHADOWMAP_SCALE},
				{zonetool::iw5::CONST_SRC_CODE_ZNEAR, zonetool::iw6::CONST_SRC_CODE_ZNEAR},
				{zonetool::iw5::CONST_SRC_CODE_LIGHTING_LOOKUP_SCALE, zonetool::iw6::CONST_SRC_CODE_LIGHTING_LOOKUP_SCALE},
				{zonetool::iw5::CONST_SRC_CODE_DEBUG_BUMPMAP, zonetool::iw6::CONST_SRC_CODE_DEBUG_BUMPMAP},
				{zonetool::iw5::CONST_SRC_CODE_MATERIAL_COLOR, zonetool::iw6::CONST_SRC_CODE_MATERIAL_COLOR},
				{zonetool::iw5::CONST_SRC_CODE_FOG, zonetool::iw6::CONST_SRC_CODE_FOG},
				{zonetool::iw5::CONST_SRC_CODE_FOG_COLOR_LINEAR, zonetool::iw6::CONST_SRC_CODE_FOG_COLOR_LINEAR},
				{zonetool::iw5::CONST_SRC_CODE_FOG_COLOR_GAMMA, zonetool::iw6::CONST_SRC_CODE_FOG_COLOR_GAMMA},
				{zonetool::iw5::CONST_SRC_CODE_FOG_SUN_CONSTS, zonetool::iw6::CONST_SRC_CODE_FOG_SUN_CONSTS},
				{zonetool::iw5::CONST_SRC_CODE_FOG_SUN_COLOR_LINEAR, zonetool::iw6::CONST_SRC_CODE_FOG_SUN_COLOR_LINEAR},
				{zonetool::iw5::CONST_SRC_CODE_FOG_SUN_COLOR_GAMMA, zonetool::iw6::CONST_SRC_CODE_FOG_SUN_COLOR_GAMMA},
				{zonetool::iw5::CONST_SRC_CODE_FOG_SUN_DIR, zonetool::iw6::CONST_SRC_CODE_FOG_SUN_DIR},
				{zonetool::iw5::CONST_SRC_CODE_GLOW_SETUP, zonetool::iw6::CONST_SRC_CODE_GLOW_SETUP},
				{zonetool::iw5::CONST_SRC_CODE_GLOW_APPLY, zonetool::iw6::CONST_SRC_CODE_GLOW_APPLY},
				{zonetool::iw5::CONST_SRC_CODE_COLOR_BIAS, zonetool::iw6::CONST_SRC_CODE_COLOR_BIAS},
				{zonetool::iw5::CONST_SRC_CODE_COLOR_TINT_BASE, zonetool::iw6::CONST_SRC_CODE_COLOR_TINT_BASE},
				{zonetool::iw5::CONST_SRC_CODE_COLOR_TINT_DELTA, zonetool::iw6::CONST_SRC_CODE_COLOR_TINT_DELTA},
				{zonetool::iw5::CONST_SRC_CODE_OUTDOOR_FEATHER_PARMS, zonetool::iw6::CONST_SRC_CODE_OUTDOOR_FEATHER_PARMS},
				{zonetool::iw5::CONST_SRC_CODE_SUN_SHADOWMAP_PIXEL_ADJUST, zonetool::iw6::CONST_SRC_CODE_SUN_SHADOWMAP_PIXEL_ADJUST},
				{zonetool::iw5::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST, zonetool::iw6::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST},
				{zonetool::iw5::CONST_SRC_CODE_THERMAL_COLOR_OFFSET, zonetool::iw6::CONST_SRC_CODE_THERMAL_COLOR_OFFSET},
				{zonetool::iw5::CONST_SRC_CODE_BASE_LIGHTING_COORDS, zonetool::iw6::CONST_SRC_CODE_BASE_LIGHTING_COORDS},
				{zonetool::iw5::CONST_SRC_CODE_LIGHT_PROBE_AMBIENT, zonetool::iw6::CONST_SRC_CODE_LIGHT_PROBE_AMBIENT},
				{zonetool::iw5::CONST_SRC_CODE_NEARPLANE_ORG, zonetool::iw6::CONST_SRC_CODE_NEARPLANE_ORG},
				{zonetool::iw5::CONST_SRC_CODE_NEARPLANE_DX, zonetool::iw6::CONST_SRC_CODE_NEARPLANE_DX},
				{zonetool::iw5::CONST_SRC_CODE_NEARPLANE_DY, zonetool::iw6::CONST_SRC_CODE_NEARPLANE_DY},
				{zonetool::iw5::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_SCALE, zonetool::iw6::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_SCALE},
				{zonetool::iw5::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_OFFSET, zonetool::iw6::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_OFFSET},
				{zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX0, zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX0},
				{zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX1, zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX1},
				{zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX2, zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX2},
				{zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR0, zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR0},
				{zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR1, zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR1},
				{zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR2, zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR2},
				{zonetool::iw5::CONST_SRC_CODE_CODE_MESH_ARG_0, zonetool::iw6::CONST_SRC_CODE_CODE_MESH_ARG_0},
				{zonetool::iw5::CONST_SRC_CODE_CODE_MESH_ARG_1, zonetool::iw6::CONST_SRC_CODE_CODE_MESH_ARG_1},
				{zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_VIEW_MATRIX, zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_VIEW_MATRIX},
				{zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_MATRIX, zonetool::iw6::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_MATRIX},
				{zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_PROJECTION_MATRIX, zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_PROJECTION_MATRIX},
				{zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX, zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX},
				{zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_PROJECTION_MATRIX, zonetool::iw6::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_PROJECTION_MATRIX},
				{zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX, zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX},
				{zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX, zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX},
				{zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0, zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0},
				{zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX0, zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX0},
				{zonetool::iw5::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX0, zonetool::iw6::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX0},
				{zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX0, zonetool::iw6::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX0},
				{zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0, zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0},
				{zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX1, zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX1},
				{zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX2, zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX2},
			};

			const std::unordered_map<std::uint32_t, std::array<float, 4>> removed_constants =
			{
				{zonetool::iw5::CONST_SRC_CODE_COLOR_SATURATION_R, {1.0f, 0.0f, 0.0f, 0.0f}},
				{zonetool::iw5::CONST_SRC_CODE_COLOR_SATURATION_G, {0.0f, 1.0f, 0.0f, 0.0f}},
				{zonetool::iw5::CONST_SRC_CODE_COLOR_SATURATION_B, {0.0f, 0.0f, 1.0f, 0.0f}},
			};

			const std::unordered_map<std::uint32_t, std::uint32_t> code_textures =
			{
				{zonetool::iw5::TEXTURE_SRC_CODE_BLACK, zonetool::iw6::TEXTURE_SRC_CODE_BLACK},
				{zonetool::iw5::TEXTURE_SRC_CODE_WHITE, zonetool::iw6::TEXTURE_SRC_CODE_WHITE},
				{zonetool::iw5::TEXTURE_SRC_CODE_IDENTITY_NORMAL_MAP, zonetool::iw6::TEXTURE_SRC_CODE_IDENTITY_NORMAL_MAP},
				{zonetool::iw5::TEXTURE_SRC_CODE_MODEL_LIGHTING, zonetool::iw6::TEXTURE_SRC_CODE_MODEL_LIGHTING},
				{zonetool::iw5::TEXTURE_SRC_CODE_SHADOWMAP_SUN, zonetool::iw6::TEXTURE_SRC_CODE_SHADOWMAP_SUN},
				{zonetool::iw5::TEXTURE_SRC_CODE_SHADOWMAP_SPOT, zonetool::iw6::TEXTURE_SRC_CODE_SHADOWMAP_SPOT},
				{zonetool::iw5::TEXTURE_SRC_CODE_FEEDBACK, zonetool::iw6::TEXTURE_SRC_CODE_FEEDBACK},
				{zonetool::iw5::TEXTURE_SRC_CODE_RESOLVED_POST_SUN, zonetool::iw6::TEXTURE_SRC_CODE_RESOLVED_POST_SUN},
				{zonetool::iw5::TEXTURE_SRC_CODE_RESOLVED_SCENE, zonetool::iw6::TEXTURE_SRC_CODE_RESOLVED_SCENE},
				{zonetool::iw5::TEXTURE_SRC_CODE_POST_EFFECT_0, zonetool::iw6::TEXTURE_SRC_CODE_POST_EFFECT_0},
				{zonetool::iw5::TEXTURE_SRC_CODE_POST_EFFECT_1, zonetool::iw6::TEXTURE_SRC_CODE_POST_EFFECT_1},
				{zonetool::iw5::TEXTURE_SRC_CODE_LIGHT_ATTENUATION, zonetool::iw6::TEXTURE_SRC_CODE_LIGHT_ATTENUATION},
				{zonetool::iw5::TEXTURE_SRC_CODE_OUTDOOR, zonetool::iw6::TEXTURE_SRC_CODE_OUTDOOR},
				{zonetool::iw5::TEXTURE_SRC_CODE_FLOATZ, zonetool::iw6::TEXTURE_SRC_CODE_FLOATZ},
				{zonetool::iw5::TEXTURE_SRC_CODE_CASE_TEXTURE, zonetool::iw6::TEXTURE_SRC_CODE_CASE_TEXTURE},
				{zonetool::iw5::TEXTURE_SRC_CODE_CINEMATIC_Y, zonetool::iw6::TEXTURE_SRC_CODE_CINEMATIC_Y},
				{zonetool::iw5::TEXTURE_SRC_CODE_CINEMATIC_CR, zonetool::iw6::TEXTURE_SRC_CODE_CINEMATIC_CR},
				{zonetool::iw5::TEXTURE_SRC_CODE_CINEMATIC_CB, zonetool::iw6::TEXTURE_SRC_CODE_CINEMATIC_CB},
				{zonetool::iw5::TEXTURE_SRC_CODE_CINEMATIC_A, zonetool::iw6::TEXTURE_SRC_CODE_CINEMATIC_A},
				{zonetool::iw5::TEXTURE_SRC_CODE_PIP_SCENE, zonetool::iw6::TEXTURE_SRC_CODE_PIP_SCENE},
			};

			constexpr std::array light_attenuations =
			{
				zonetool::iw6::TEXTURE_SRC_CODE_LIGHT_ATTENUATION, zonetool::iw6::TEXTURE_SRC_CODE_LIGHT_ATTENUATION1,
				zonetool::iw6::TEXTURE_SRC_CODE_LIGHT_ATTENUATION2, zonetool::iw6::TEXTURE_SRC_CODE_LIGHT_ATTENUATION3,
			};

			const std::vector<constant_range> shared_ranges =
			{
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0, CB_PER_PRIM, 0, 4},
				{zonetool::iw6::CONST_SRC_CODE_BASE_LIGHTING_COORDS, CB_PER_PRIM, 4, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_PROBE_AMBIENT, CB_PER_PRIM, 4, 1},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0, CB_PER_PRIM, 8, 4},
				{zonetool::iw6::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX0, CB_PER_PRIM, 12, 4},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX, CB_PER_PRIM, 16, 4},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX0, CB_PER_PRIM, 20, 4},
				{zonetool::iw6::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX0, CB_PER_PRIM, 24, 4},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX1, CB_PER_PRIM, 28, 4},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX2, CB_PER_PRIM, 32, 4},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX, CB_PER_OBJECT, 0, 4},
				{zonetool::iw6::CONST_SRC_CODE_EYEOFFSET, CB_STABLE, 0, 1},
				{zonetool::iw6::CONST_SRC_CODE_FOG, CB_STABLE, 1, 1},
				{zonetool::iw6::CONST_SRC_CODE_FOG_COLOR_LINEAR, CB_STABLE, 2, 1},
				{zonetool::iw6::CONST_SRC_CODE_FOG_COLOR_GAMMA, CB_STABLE, 3, 1},
				{zonetool::iw6::CONST_SRC_CODE_FOG_SUN_CONSTS, CB_STABLE, 4, 1},
				{zonetool::iw6::CONST_SRC_CODE_FOG_SUN_COLOR_LINEAR, CB_STABLE, 5, 1},
				{zonetool::iw6::CONST_SRC_CODE_FOG_SUN_COLOR_GAMMA, CB_STABLE, 6, 1},
				{zonetool::iw6::CONST_SRC_CODE_FOG_SUN_DIR, CB_STABLE, 7, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHTING_LOOKUP_SCALE, CB_STABLE, 8, 1},
				{zonetool::iw6::CONST_SRC_CODE_SHADOWMAP_SWITCH_PARTITION, CB_STABLE, 9, 1},
				{zonetool::iw6::CONST_SRC_CODE_SHADOWMAP_SCALE, CB_STABLE, 10, 1},
				{zonetool::iw6::CONST_SRC_CODE_SUN_SHADOWMAP_PIXEL_ADJUST, CB_STABLE, 11, 1},
				{zonetool::iw6::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST, CB_STABLE, 12, 1},
				{zonetool::iw6::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST_1, CB_STABLE, 13, 1},
				{zonetool::iw6::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST_ARRAY_0, CB_STABLE, 14, 1},
				{zonetool::iw6::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST_ARRAY_1, CB_STABLE, 15, 1},
				{zonetool::iw6::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST_ARRAY_2, CB_STABLE, 16, 1},
				{zonetool::iw6::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST_ARRAY_3, CB_STABLE, 17, 1},
				{zonetool::iw6::CONST_SRC_CODE_ZNEAR, CB_STABLE, 18, 1},
				{zonetool::iw6::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_SCALE, CB_STABLE, 19, 1},
				{zonetool::iw6::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_OFFSET, CB_STABLE, 20, 1},
				{zonetool::iw6::CONST_SRC_CODE_GAMETIME, CB_STABLE, 21, 1},
				{zonetool::iw6::CONST_SRC_CODE_MATERIAL_COLOR, CB_STABLE, 22, 1},
				{zonetool::iw6::CONST_SRC_CODE_DEBUG_BUMPMAP, CB_STABLE, 23, 1},
				{zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_COLOR, CB_STABLE, 24, 1},
				{zonetool::iw6::CONST_SRC_CODE_THERMAL_COLOR_OFFSET, CB_STABLE, 25, 1},
				{zonetool::iw6::CONST_SRC_CODE_OUTDOOR_FEATHER_PARMS, CB_STABLE, 26, 1},
				{zonetool::iw6::CONST_SRC_CODE_GLOW_SETUP, CB_STABLE, 27, 1},
				{zonetool::iw6::CONST_SRC_CODE_GLOW_APPLY, CB_STABLE, 28, 1},
				{zonetool::iw6::CONST_SRC_CODE_COLOR_BIAS, CB_STABLE, 29, 1},
				{zonetool::iw6::CONST_SRC_CODE_COLOR_TINT_BASE, CB_STABLE, 30, 1},
				{zonetool::iw6::CONST_SRC_CODE_COLOR_TINT_DELTA, CB_STABLE, 31, 1},
				{zonetool::iw6::CONST_SRC_CODE_RENDER_TARGET_SIZE, CB_STABLE, 32, 1},
				{zonetool::iw6::CONST_SRC_CODE_NEARPLANE_ORG, CB_STABLE, 33, 1},
				{zonetool::iw6::CONST_SRC_CODE_NEARPLANE_DX, CB_STABLE, 34, 1},
				{zonetool::iw6::CONST_SRC_CODE_NEARPLANE_DY, CB_STABLE, 35, 1},
			};

			const std::vector<constant_range> pair_ranges =
			{
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX, CB_PER_OBJECT, 4, 4},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX1, CB_PER_OBJECT, 8, 4},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION, CB_PER_OBJECT, 12, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_DIFFUSE, CB_PER_OBJECT, 13, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPECULAR, CB_PER_OBJECT, 14, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTDIR, CB_PER_OBJECT, 15, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTFACTORS, CB_PER_OBJECT, 16, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION1, CB_PER_OBJECT, 17, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_DIFFUSE1, CB_PER_OBJECT, 18, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPECULAR1, CB_PER_OBJECT, 19, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTDIR1, CB_PER_OBJECT, 20, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTFACTORS1, CB_PER_OBJECT, 21, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT, CB_PER_OBJECT, 22, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT1, CB_PER_OBJECT, 23, 1},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_VIEW_MATRIX, CB_PER_OBJECT, 24, 4},
				{zonetool::iw6::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_MATRIX, CB_PER_OBJECT, 28, 4},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_PROJECTION_MATRIX, CB_PER_OBJECT, 32, 4},
				{zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX0, CB_PER_OBJECT, 36, 1},
				{zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX1, CB_PER_OBJECT, 37, 1},
				{zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX2, CB_PER_OBJECT, 38, 1},
				{zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR0, CB_PER_OBJECT, 39, 1},
				{zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR1, CB_PER_OBJECT, 40, 1},
				{zonetool::iw6::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR2, CB_PER_OBJECT, 41, 1},
				{zonetool::iw6::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_PROJECTION_MATRIX, CB_PER_OBJECT, 42, 4},
				{zonetool::iw6::CONST_SRC_CODE_CODE_MESH_ARG_0, CB_PER_OBJECT, 46, 1},
				{zonetool::iw6::CONST_SRC_CODE_CODE_MESH_ARG_1, CB_PER_OBJECT, 47, 1},
			};

			const std::vector<constant_range> dynamic_ranges =
			{
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX, CB_PER_OBJECT, 4, 4},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX1, CB_PER_OBJECT, 8, 4},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX2, CB_PER_OBJECT, 12, 4},
				{zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX3, CB_PER_OBJECT, 16, 4},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION_DB_ARRAY_0, CB_PER_OBJECT, 20, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION_DB_ARRAY_1, CB_PER_OBJECT, 21, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION_DB_ARRAY_2, CB_PER_OBJECT, 22, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION_DB_ARRAY_3, CB_PER_OBJECT, 23, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_DIFFUSE_DB_ARRAY_0, CB_PER_OBJECT, 24, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_DIFFUSE_DB_ARRAY_1, CB_PER_OBJECT, 25, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_DIFFUSE_DB_ARRAY_2, CB_PER_OBJECT, 26, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_DIFFUSE_DB_ARRAY_3, CB_PER_OBJECT, 27, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPECULAR_DB_ARRAY_0, CB_PER_OBJECT, 28, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPECULAR_DB_ARRAY_1, CB_PER_OBJECT, 29, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPECULAR_DB_ARRAY_2, CB_PER_OBJECT, 30, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPECULAR_DB_ARRAY_3, CB_PER_OBJECT, 31, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTDIR_DB_ARRAY_0, CB_PER_OBJECT, 32, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTDIR_DB_ARRAY_1, CB_PER_OBJECT, 33, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTDIR_DB_ARRAY_2, CB_PER_OBJECT, 34, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTDIR_DB_ARRAY_3, CB_PER_OBJECT, 35, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTFACTORS_DB_ARRAY_0, CB_PER_OBJECT, 36, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTFACTORS_DB_ARRAY_1, CB_PER_OBJECT, 37, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTFACTORS_DB_ARRAY_2, CB_PER_OBJECT, 38, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTFACTORS_DB_ARRAY_3, CB_PER_OBJECT, 39, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_DYN_TYPES, CB_PER_OBJECT, 40, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_DYN_SHADOW_TYPES, CB_PER_OBJECT, 41, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_DYN_COUNT, CB_PER_OBJECT, 42, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT_DB_ARRAY_0, CB_PER_OBJECT, 43, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT_DB_ARRAY_1, CB_PER_OBJECT, 44, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT_DB_ARRAY_2, CB_PER_OBJECT, 45, 1},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT_DB_ARRAY_3, CB_PER_OBJECT, 46, 1},
			};

			const std::unordered_map<std::uint32_t, std::uint32_t> dynamic_constants =
			{
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION, zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION_DB_ARRAY_0},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_DIFFUSE, zonetool::iw6::CONST_SRC_CODE_LIGHT_DIFFUSE_DB_ARRAY_0},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPECULAR, zonetool::iw6::CONST_SRC_CODE_LIGHT_SPECULAR_DB_ARRAY_0},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTDIR, zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTDIR_DB_ARRAY_0},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTFACTORS, zonetool::iw6::CONST_SRC_CODE_LIGHT_SPOTFACTORS_DB_ARRAY_0},
				{zonetool::iw6::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT, zonetool::iw6::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT_DB_ARRAY_0},
			};

			std::uint32_t convert_code_constant(const std::uint32_t constant, const light_slot& light)
			{
				const auto iter = code_constants.find(constant);
				if (iter == code_constants.end())
				{
					throw std::runtime_error(utils::string::va("code constant %u has no iw6 counterpart", constant));
				}

				return get_light_constant(iter->second, light);
			}

			const constant_range* find_range(const std::vector<constant_range>& ranges, const std::function<bool(const constant_range&)>& accept)
			{
				const auto iter = std::ranges::find_if(ranges, accept);
				return iter == ranges.end() ? nullptr : &*iter;
			}

			const constant_range& find_range(const bool is_dynamic, const std::function<bool(const constant_range&)>& accept, const char* what, const std::uint32_t value)
			{
				const auto range = find_range(shared_ranges, accept);
				const auto light_range = range ? range : find_range(is_dynamic ? dynamic_ranges : pair_ranges, accept);
				if (!light_range)
				{
					throw std::runtime_error(utils::string::va("%s %u has no iw6 register", what, value));
				}

				return *light_range;
			}

			bool is_per_object_texture(const std::uint32_t texture)
			{
				return std::ranges::find(light_attenuations, static_cast<zonetool::iw6::MaterialTextureSource>(texture)) != light_attenuations.end()
					|| texture == zonetool::iw6::TEXTURE_SRC_CODE_FEEDBACK
					|| (texture >= zonetool::iw6::TEXTURE_SRC_CODE_CINEMATIC_Y && texture <= zonetool::iw6::TEXTURE_SRC_CODE_CINEMATIC_A);
			}

			void assign_material_slots(std::map<std::uint32_t, std::uint32_t>& slots, std::uint32_t next)
			{
				for (auto& [hash, slot] : slots)
				{
					slot = hash == 0xA0AB1041 ? 0 : next++; // colorMap
				}
			}

			std::uint32_t assign_code_slots(std::map<std::uint32_t, std::uint32_t>& slots)
			{
				auto next = 4u; // 1 to 3 are the custom samplers
				for (auto& slot : slots | std::views::values)
				{
					slot = next++;
				}

				return next;
			}

			zonetool::iw6::MaterialShaderArgument make_argument(const std::uint8_t type, const std::uint8_t stages, const std::uint32_t dest)
			{
				zonetool::iw6::MaterialShaderArgument argument{};
				argument.type = type;
				argument.shader = stages;
				argument.dest = static_cast<std::uint16_t>(dest);
				return argument;
			}

			std::set<std::uint32_t> get_rows(const dxbc::resource_usage& usage, const std::uint32_t buffer)
			{
				const auto rows = usage.rows.find(buffer);
				return rows == usage.rows.end() ? std::set<std::uint32_t>{} : rows->second;
			}

			void add_code_constants(pass_arguments& arguments, const shader_program& vertex, const shader_program& pixel, const bool is_dynamic)
			{
				std::map<std::pair<std::uint32_t, std::uint32_t>, std::pair<constant_range, std::uint8_t>> ranges;
				const auto add_program = [&](const shader_program& program, const std::uint8_t stage)
				{
					const auto unused_lighting = static_cast<std::uint32_t>(program.uses_ambient
						? zonetool::iw6::CONST_SRC_CODE_BASE_LIGHTING_COORDS
						: zonetool::iw6::CONST_SRC_CODE_LIGHT_PROBE_AMBIENT);
					for (const auto buffer : {CB_PER_PRIM, CB_PER_OBJECT, CB_STABLE})
					{
						for (const auto row : get_rows(program.usage, buffer))
						{
							const auto& range = find_range(is_dynamic, [&](const constant_range& entry)
							{
								return entry.buffer == buffer && row >= entry.row && row < entry.row + entry.count
									&& entry.constant != unused_lighting;
							}, "constant row", row);

							auto& entry = ranges.try_emplace({range.buffer, range.row}, range, std::uint8_t{}).first->second;
							entry.second |= stage;
						}
					}
				};

				add_program(vertex, zonetool::iw6::MTL_ARG_STAGE_VERTEX);
				add_program(pixel, zonetool::iw6::MTL_ARG_STAGE_PIXEL);

				const std::array lists{&arguments.per_prim, &arguments.per_object, &arguments.stable};
				for (const auto& [range, stages] : ranges | std::views::values)
				{
					auto argument = make_argument(zonetool::iw6::MTL_ARG_CODE_CONST, stages, range.row);
					argument.u.codeConst.index = static_cast<std::uint16_t>(range.constant);
					argument.u.codeConst.firstRow = 0;
					argument.u.codeConst.rowCount = static_cast<std::uint8_t>(range.count);
					lists[range.buffer]->emplace_back(argument);

					auto& size = arguments.buffer_sizes[range.buffer];
					size = std::max<std::uint32_t>(size, (range.row + range.count) * sizeof(float[4]));
				}
			}

			void add_material_constants(pass_arguments& arguments, const std::map<std::uint32_t, std::uint32_t>& rows, const shader_program& program, const std::uint8_t stage)
			{
				const auto used = get_rows(program.usage, CB_MATERIAL);
				for (const auto& [hash, row] : rows)
				{
					if (used.contains(row))
					{
						auto argument = make_argument(zonetool::iw6::MTL_ARG_MATERIAL_CONST, stage, row);
						argument.u.nameHash = hash;
						arguments.stable.emplace_back(argument);
						arguments.has_material_constants = true;
					}
				}
			}

			void add_textures(pass_arguments& arguments, const register_map& registers, const shader_program& pixel)
			{
				const auto add_code = [&](const std::map<std::uint32_t, std::uint32_t>& slots, const std::set<std::uint32_t>& used, const std::uint8_t type)
				{
					for (const auto& [source, slot] : slots)
					{
						if (used.contains(slot))
						{
							auto argument = make_argument(type, zonetool::iw6::MTL_ARG_STAGE_PIXEL, slot);
							argument.u.codeSampler = source;
							(is_per_object_texture(source) ? arguments.per_object : arguments.stable).emplace_back(argument);
						}
					}
				};

				const auto add_material = [&](const std::map<std::uint32_t, std::uint32_t>& slots, const std::set<std::uint32_t>& used, const std::uint8_t type)
				{
					for (const auto& [hash, slot] : slots)
					{
						if (used.contains(slot))
						{
							auto argument = make_argument(type, zonetool::iw6::MTL_ARG_STAGE_PIXEL, slot);
							argument.u.nameHash = hash;
							arguments.stable.emplace_back(argument);
						}
					}
				};

				add_code(registers.code_textures, pixel.usage.textures, zonetool::iw6::MTL_ARG_CODE_TEXTURE);
				add_code(registers.code_samplers, pixel.usage.samplers, zonetool::iw6::MTL_ARG_CODE_SAMPLER);
				add_material(registers.material_textures, pixel.usage.textures, zonetool::iw6::MTL_ARG_MATERIAL_TEXTURE);
				add_material(registers.material_samplers, pixel.usage.samplers, zonetool::iw6::MTL_ARG_MATERIAL_SAMPLER);

				for (auto i = 0u; i < 3; i++)
				{
					if (pixel.usage.textures.contains(i + 1))
					{
						arguments.custom_sampler_flags |= 1 << i;
					}
				}
			}

			void sort_arguments(std::vector<zonetool::iw6::MaterialShaderArgument>& arguments)
			{
				std::ranges::stable_sort(arguments, {}, [](const zonetool::iw6::MaterialShaderArgument& argument)
				{
					const auto is_material_argument = argument.type == zonetool::iw6::MTL_ARG_MATERIAL_CONST ||
						argument.type == zonetool::iw6::MTL_ARG_MATERIAL_TEXTURE || argument.type == zonetool::iw6::MTL_ARG_MATERIAL_SAMPLER;
					return std::make_tuple(argument.type, is_material_argument ? argument.u.nameHash : 0u, argument.dest);
				});
			}
		}

		std::uint32_t argument_count(const MaterialPass& pass)
		{
			return pass.args ? pass.perPrimArgCount + pass.perObjArgCount + pass.stableArgCount : 0u;
		}

		std::uint32_t get_light_constant(const std::uint32_t constant, const light_slot& light)
		{
			switch (constant)
			{
			case zonetool::iw6::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX:
				return constant + light.index * 4;
			case zonetool::iw6::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST:
				return light.index + (light.is_dynamic ? zonetool::iw6::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST_ARRAY_0 : zonetool::iw6::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST);
			default:
			{
				const auto dynamic_constant = dynamic_constants.find(constant);
				if (dynamic_constant == dynamic_constants.end())
				{
					return constant;
				}

				return light.is_dynamic
					? dynamic_constant->second + light.index
					: constant + light.index * (zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION1 - zonetool::iw6::CONST_SRC_CODE_LIGHT_POSITION);
			}
			}
		}

		std::uint32_t convert_code_texture(const std::uint32_t texture, const light_slot& light)
		{
			const auto iter = code_textures.find(texture);
			if (iter == code_textures.end())
			{
				throw std::runtime_error(utils::string::va("code texture %u has no iw6 counterpart", texture));
			}

			switch (iter->second)
			{
			case zonetool::iw6::TEXTURE_SRC_CODE_SHADOWMAP_SPOT:
				return iter->second + light.index;
			case zonetool::iw6::TEXTURE_SRC_CODE_LIGHT_ATTENUATION:
				return light_attenuations.at(light.index);
			default:
				return iter->second;
			}
		}

		std::uint32_t get_sampler_source(const std::uint32_t texture)
		{
			if (texture >= zonetool::iw6::TEXTURE_SRC_CODE_SHADOWMAP_SUN && texture <= zonetool::iw6::TEXTURE_SRC_CODE_SHADOWMAP_SPOT_3)
			{
				return zonetool::iw6::TEXTURE_SRC_CODE_SHADOWMAP_SUN;
			}

			const auto is_attenuation = std::ranges::find(light_attenuations, static_cast<zonetool::iw6::MaterialTextureSource>(texture)) != light_attenuations.end();
			return is_attenuation ? zonetool::iw6::TEXTURE_SRC_CODE_LIGHT_ATTENUATION : texture;
		}

		constant_range find_constant_range(const std::uint32_t constant, const bool is_dynamic)
		{
			return find_range(is_dynamic, [&](const constant_range& entry)
			{
				return entry.constant == constant;
			}, "code constant", constant);
		}

		dxbc::operand_t constant_operand(const std::uint32_t constant, const std::uint32_t row, const bool is_dynamic)
		{
			const auto range = find_constant_range(constant, is_dynamic);
			return asm_::cb(range.buffer, range.row + row);
		}

		sm3_to_dxbc::constant_value bind_code_constant(const MaterialShaderArgument& argument, const std::uint32_t row, const light_slot& light, const bool drops_fog)
		{
			const auto constant = static_cast<std::uint32_t>(argument.u.codeConst.index);
			if (constant == zonetool::iw5::CONST_SRC_CODE_FOG && drops_fog)
			{
				return dxbc::float_row(0.0f, 1.0f, 0.0f, 0.0f); // fog factor 1
			}

			const auto removed = removed_constants.find(constant);
			if (removed != removed_constants.end())
			{
				return std::bit_cast<dxbc::literal_row>(removed->second);
			}

			return constant_operand(convert_code_constant(constant, light), argument.u.codeConst.firstRow + row, light.is_dynamic);
		}

		void add_pass_registers(register_map& registers, const MaterialPass& pass)
		{
			const auto count = argument_count(pass);
			for (auto i = 0u; i < count; i++)
			{
				const auto& argument = pass.args.get()[i];
				switch (argument.type)
				{
				case zonetool::iw5::MTL_ARG_MATERIAL_VERTEX_CONST:
					registers.vertex_rows[argument.u.nameHash] = 0;
					break;
				case zonetool::iw5::MTL_ARG_MATERIAL_PIXEL_CONST:
					registers.pixel_rows[argument.u.nameHash] = 0;
					break;
				case zonetool::iw5::MTL_ARG_MATERIAL_PIXEL_SAMPLER:
					registers.material_textures[argument.u.nameHash] = 0;
					registers.material_samplers[argument.u.nameHash] = 0;
					break;
				case zonetool::iw5::MTL_ARG_CODE_PIXEL_SAMPLER:
				{
					const auto texture = convert_code_texture(argument.u.codeSampler, {});
					registers.code_textures[texture] = 0;
					registers.code_samplers[get_sampler_source(texture)] = 0;
					break;
				}
				default:
					break;
				}
			}
		}

		void assign_registers(register_map& registers, const bool has_light_pairs)
		{
			if (has_light_pairs)
			{
				for (auto i = 1u; i < light_attenuations.size(); i++)
				{
					for (const auto texture : {zonetool::iw5::TEXTURE_SRC_CODE_SHADOWMAP_SPOT, zonetool::iw5::TEXTURE_SRC_CODE_LIGHT_ATTENUATION})
					{
						if (registers.code_textures.contains(convert_code_texture(texture, {})))
						{
							registers.code_textures[convert_code_texture(texture, {i, true})] = 0;
						}
					}
				}
			}

			assign_material_slots(registers.material_textures, assign_code_slots(registers.code_textures));
			assign_material_slots(registers.material_samplers, assign_code_slots(registers.code_samplers));

			for (const auto rows : {&registers.vertex_rows, &registers.pixel_rows})
			{
				auto next = 0u;
				for (auto& row : *rows | std::views::values)
				{
					row = next++;
				}
			}

			for (const auto slot : registers.material_samplers | std::views::values)
			{
				if (slot >= D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT)
				{
					throw std::runtime_error("techset uses too many samplers");
				}
			}
		}

		shader_program make_program(const char* source_name, std::string code)
		{
			std::string name = source_name;
			if (name.ends_with(".hlsl"))
			{
				name.resize(name.size() - std::strlen(".hlsl"));
			}

			std::ranges::replace(name, '/', '_');
			const auto hash = utils::cryptography::crc32::compute(reinterpret_cast<const std::uint8_t*>(code.data()), code.size());

			shader_program program{};
			program.name = std::format("{}_{:08x}", name, hash);
			program.usage = dxbc::collect_usage(alys::shader::shader_object::parse(code).get_instructions());
			program.code = std::move(code);
			return program;
		}

		pass_arguments create_arguments(const register_map& registers, const shader_program& vertex, const shader_program& pixel, const bool is_dynamic)
		{
			pass_arguments arguments{};
			add_code_constants(arguments, vertex, pixel, is_dynamic);
			add_material_constants(arguments, registers.vertex_rows, vertex, zonetool::iw6::MTL_ARG_STAGE_VERTEX);
			add_material_constants(arguments, registers.pixel_rows, pixel, zonetool::iw6::MTL_ARG_STAGE_PIXEL);
			add_textures(arguments, registers, pixel);

			sort_arguments(arguments.per_prim);
			sort_arguments(arguments.per_object);
			sort_arguments(arguments.stable);
			return arguments;
		}
	}
}
