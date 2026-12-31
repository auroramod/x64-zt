#include <std_include.hpp>

#include "../include.hpp"
#include "techset.hpp"

namespace zonetool::iw3::converter::iw4
{
	namespace techset
	{
		namespace
		{
			const std::unordered_map<unsigned int, unsigned int> technique_sources =
			{
				{zonetool::iw4::TECHNIQUE_DEPTH_PREPASS, zonetool::iw3::TECHNIQUE_DEPTH_PREPASS},
				{zonetool::iw4::TECHNIQUE_BUILD_FLOAT_Z, zonetool::iw3::TECHNIQUE_BUILD_FLOAT_Z},
				{zonetool::iw4::TECHNIQUE_BUILD_SHADOWMAP_DEPTH, zonetool::iw3::TECHNIQUE_BUILD_SHADOWMAP_DEPTH},
				{zonetool::iw4::TECHNIQUE_BUILD_SHADOWMAP_COLOR, zonetool::iw3::TECHNIQUE_BUILD_SHADOWMAP_COLOR},
				{zonetool::iw4::TECHNIQUE_UNLIT, zonetool::iw3::TECHNIQUE_UNLIT},
				{zonetool::iw4::TECHNIQUE_EMISSIVE, zonetool::iw3::TECHNIQUE_EMISSIVE},
				{zonetool::iw4::TECHNIQUE_EMISSIVE_DFOG, zonetool::iw3::TECHNIQUE_EMISSIVE},
				{zonetool::iw4::TECHNIQUE_EMISSIVE_SHADOW, zonetool::iw3::TECHNIQUE_EMISSIVE_SHADOW},
				{zonetool::iw4::TECHNIQUE_EMISSIVE_SHADOW_DFOG, zonetool::iw3::TECHNIQUE_EMISSIVE_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT, zonetool::iw3::TECHNIQUE_LIT},
				{zonetool::iw4::TECHNIQUE_LIT_DFOG, zonetool::iw3::TECHNIQUE_LIT},
				{zonetool::iw4::TECHNIQUE_LIT_SUN, zonetool::iw3::TECHNIQUE_LIT_SUN},
				{zonetool::iw4::TECHNIQUE_LIT_SUN_DFOG, zonetool::iw3::TECHNIQUE_LIT_SUN},
				{zonetool::iw4::TECHNIQUE_LIT_SUN_SHADOW, zonetool::iw3::TECHNIQUE_LIT_SUN_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT_SUN_SHADOW_DFOG, zonetool::iw3::TECHNIQUE_LIT_SUN_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT_SPOT, zonetool::iw3::TECHNIQUE_LIT_SPOT},
				{zonetool::iw4::TECHNIQUE_LIT_SPOT_DFOG, zonetool::iw3::TECHNIQUE_LIT_SPOT},
				{zonetool::iw4::TECHNIQUE_LIT_SPOT_SHADOW, zonetool::iw3::TECHNIQUE_LIT_SPOT_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT_SPOT_SHADOW_DFOG, zonetool::iw3::TECHNIQUE_LIT_SPOT_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT_OMNI, zonetool::iw3::TECHNIQUE_LIT_OMNI},
				{zonetool::iw4::TECHNIQUE_LIT_OMNI_DFOG, zonetool::iw3::TECHNIQUE_LIT_OMNI},
				{zonetool::iw4::TECHNIQUE_LIT_OMNI_SHADOW, zonetool::iw3::TECHNIQUE_LIT_OMNI_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT_OMNI_SHADOW_DFOG, zonetool::iw3::TECHNIQUE_LIT_OMNI_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED, zonetool::iw3::TECHNIQUE_LIT_INSTANCED},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_DFOG, zonetool::iw3::TECHNIQUE_LIT_INSTANCED},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SUN, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_SUN},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SUN_DFOG, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_SUN},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SUN_SHADOW, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_SUN_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SUN_SHADOW_DFOG, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_SUN_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SPOT, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_SPOT},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SPOT_DFOG, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_SPOT},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW_DFOG, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_OMNI, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_OMNI},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_OMNI_DFOG, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_OMNI},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_OMNI_SHADOW, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_OMNI_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIT_INSTANCED_OMNI_SHADOW_DFOG, zonetool::iw3::TECHNIQUE_LIT_INSTANCED_OMNI_SHADOW},
				{zonetool::iw4::TECHNIQUE_LIGHT_SPOT, zonetool::iw3::TECHNIQUE_LIGHT_SPOT},
				{zonetool::iw4::TECHNIQUE_LIGHT_OMNI, zonetool::iw3::TECHNIQUE_LIGHT_OMNI},
				{zonetool::iw4::TECHNIQUE_LIGHT_SPOT_SHADOW, zonetool::iw3::TECHNIQUE_LIGHT_SPOT_SHADOW},
				{zonetool::iw4::TECHNIQUE_FAKELIGHT_NORMAL, zonetool::iw3::TECHNIQUE_FAKELIGHT_NORMAL},
				{zonetool::iw4::TECHNIQUE_FAKELIGHT_VIEW, zonetool::iw3::TECHNIQUE_FAKELIGHT_VIEW},
				{zonetool::iw4::TECHNIQUE_SUNLIGHT_PREVIEW, zonetool::iw3::TECHNIQUE_SUNLIGHT_PREVIEW},
				{zonetool::iw4::TECHNIQUE_CASE_TEXTURE, zonetool::iw3::TECHNIQUE_CASE_TEXTURE},
				{zonetool::iw4::TECHNIQUE_WIREFRAME_SOLID, zonetool::iw3::TECHNIQUE_WIREFRAME_SOLID},
				{zonetool::iw4::TECHNIQUE_WIREFRAME_SHADED, zonetool::iw3::TECHNIQUE_WIREFRAME_SHADED},
				{zonetool::iw4::TECHNIQUE_DEBUG_BUMPMAP, zonetool::iw3::TECHNIQUE_DEBUG_BUMPMAP},
				{zonetool::iw4::TECHNIQUE_DEBUG_BUMPMAP_INSTANCED, zonetool::iw3::TECHNIQUE_DEBUG_BUMPMAP_INSTANCED},
			};

			const std::unordered_map<unsigned int, unsigned int> code_constants =
			{
				{zonetool::iw3::CONST_SRC_CODE_LIGHT_POSITION, zonetool::iw4::CONST_SRC_CODE_LIGHT_POSITION},
				{zonetool::iw3::CONST_SRC_CODE_LIGHT_DIFFUSE, zonetool::iw4::CONST_SRC_CODE_LIGHT_DIFFUSE},
				{zonetool::iw3::CONST_SRC_CODE_LIGHT_SPECULAR, zonetool::iw4::CONST_SRC_CODE_LIGHT_SPECULAR},
				{zonetool::iw3::CONST_SRC_CODE_LIGHT_SPOTDIR, zonetool::iw4::CONST_SRC_CODE_LIGHT_SPOTDIR},
				{zonetool::iw3::CONST_SRC_CODE_LIGHT_SPOTFACTORS, zonetool::iw4::CONST_SRC_CODE_LIGHT_SPOTFACTORS},
				{zonetool::iw3::CONST_SRC_CODE_NEARPLANE_ORG, zonetool::iw4::CONST_SRC_CODE_NEARPLANE_ORG},
				{zonetool::iw3::CONST_SRC_CODE_NEARPLANE_DX, zonetool::iw4::CONST_SRC_CODE_NEARPLANE_DX},
				{zonetool::iw3::CONST_SRC_CODE_NEARPLANE_DY, zonetool::iw4::CONST_SRC_CODE_NEARPLANE_DY},
				{zonetool::iw3::CONST_SRC_CODE_SHADOWMAP_POLYGON_OFFSET, zonetool::iw4::CONST_SRC_CODE_SHADOWMAP_POLYGON_OFFSET},
				{zonetool::iw3::CONST_SRC_CODE_RENDER_TARGET_SIZE, zonetool::iw4::CONST_SRC_CODE_RENDER_TARGET_SIZE},
				{zonetool::iw3::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT, zonetool::iw4::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT},
				{zonetool::iw3::CONST_SRC_CODE_DOF_EQUATION_VIEWMODEL_AND_FAR_BLUR, zonetool::iw4::CONST_SRC_CODE_DOF_EQUATION_VIEWMODEL_AND_FAR_BLUR},
				{zonetool::iw3::CONST_SRC_CODE_DOF_EQUATION_SCENE, zonetool::iw4::CONST_SRC_CODE_DOF_EQUATION_SCENE},
				{zonetool::iw3::CONST_SRC_CODE_DOF_LERP_SCALE, zonetool::iw4::CONST_SRC_CODE_DOF_LERP_SCALE},
				{zonetool::iw3::CONST_SRC_CODE_DOF_LERP_BIAS, zonetool::iw4::CONST_SRC_CODE_DOF_LERP_BIAS},
				{zonetool::iw3::CONST_SRC_CODE_DOF_ROW_DELTA, zonetool::iw4::CONST_SRC_CODE_DOF_ROW_DELTA},
				{zonetool::iw3::CONST_SRC_CODE_PARTICLE_CLOUD_COLOR, zonetool::iw4::CONST_SRC_CODE_PARTICLE_CLOUD_COLOR},
				{zonetool::iw3::CONST_SRC_CODE_GAMETIME, zonetool::iw4::CONST_SRC_CODE_GAMETIME},
				{zonetool::iw3::CONST_SRC_CODE_PIXEL_COST_FRACS, zonetool::iw4::CONST_SRC_CODE_PIXEL_COST_FRACS},
				{zonetool::iw3::CONST_SRC_CODE_PIXEL_COST_DECODE, zonetool::iw4::CONST_SRC_CODE_PIXEL_COST_DECODE},
				{zonetool::iw3::CONST_SRC_CODE_FILTER_TAP_0, zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_0},
				{zonetool::iw3::CONST_SRC_CODE_FILTER_TAP_1, zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_1},
				{zonetool::iw3::CONST_SRC_CODE_FILTER_TAP_2, zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_2},
				{zonetool::iw3::CONST_SRC_CODE_FILTER_TAP_3, zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_3},
				{zonetool::iw3::CONST_SRC_CODE_FILTER_TAP_4, zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_4},
				{zonetool::iw3::CONST_SRC_CODE_FILTER_TAP_5, zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_5},
				{zonetool::iw3::CONST_SRC_CODE_FILTER_TAP_6, zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_6},
				{zonetool::iw3::CONST_SRC_CODE_FILTER_TAP_7, zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_7},
				{zonetool::iw3::CONST_SRC_CODE_COLOR_MATRIX_R, zonetool::iw4::CONST_SRC_CODE_COLOR_MATRIX_R},
				{zonetool::iw3::CONST_SRC_CODE_COLOR_MATRIX_G, zonetool::iw4::CONST_SRC_CODE_COLOR_MATRIX_G},
				{zonetool::iw3::CONST_SRC_CODE_COLOR_MATRIX_B, zonetool::iw4::CONST_SRC_CODE_COLOR_MATRIX_B},
				{zonetool::iw3::CONST_SRC_CODE_SHADOWMAP_SWITCH_PARTITION, zonetool::iw4::CONST_SRC_CODE_SHADOWMAP_SWITCH_PARTITION},
				{zonetool::iw3::CONST_SRC_CODE_SHADOWMAP_SCALE, zonetool::iw4::CONST_SRC_CODE_SHADOWMAP_SCALE},
				{zonetool::iw3::CONST_SRC_CODE_ZNEAR, zonetool::iw4::CONST_SRC_CODE_ZNEAR},
				{zonetool::iw3::CONST_SRC_CODE_SUN_POSITION, zonetool::iw4::CONST_SRC_CODE_LIGHT_POSITION},
				{zonetool::iw3::CONST_SRC_CODE_SUN_DIFFUSE, zonetool::iw4::CONST_SRC_CODE_LIGHT_DIFFUSE},
				{zonetool::iw3::CONST_SRC_CODE_SUN_SPECULAR, zonetool::iw4::CONST_SRC_CODE_LIGHT_SPECULAR},
				{zonetool::iw3::CONST_SRC_CODE_LIGHTING_LOOKUP_SCALE, zonetool::iw4::CONST_SRC_CODE_LIGHTING_LOOKUP_SCALE},
				{zonetool::iw3::CONST_SRC_CODE_DEBUG_BUMPMAP, zonetool::iw4::CONST_SRC_CODE_DEBUG_BUMPMAP},
				{zonetool::iw3::CONST_SRC_CODE_MATERIAL_COLOR, zonetool::iw4::CONST_SRC_CODE_MATERIAL_COLOR},
				{zonetool::iw3::CONST_SRC_CODE_FOG, zonetool::iw4::CONST_SRC_CODE_FOG},
				{zonetool::iw3::CONST_SRC_CODE_FOG_COLOR, zonetool::iw4::CONST_SRC_CODE_FOG_COLOR_GAMMA},
				{zonetool::iw3::CONST_SRC_CODE_GLOW_SETUP, zonetool::iw4::CONST_SRC_CODE_GLOW_SETUP},
				{zonetool::iw3::CONST_SRC_CODE_GLOW_APPLY, zonetool::iw4::CONST_SRC_CODE_GLOW_APPLY},
				{zonetool::iw3::CONST_SRC_CODE_COLOR_BIAS, zonetool::iw4::CONST_SRC_CODE_COLOR_BIAS},
				{zonetool::iw3::CONST_SRC_CODE_COLOR_TINT_BASE, zonetool::iw4::CONST_SRC_CODE_COLOR_TINT_BASE},
				{zonetool::iw3::CONST_SRC_CODE_COLOR_TINT_DELTA, zonetool::iw4::CONST_SRC_CODE_COLOR_TINT_DELTA},
				{zonetool::iw3::CONST_SRC_CODE_OUTDOOR_FEATHER_PARMS, zonetool::iw4::CONST_SRC_CODE_OUTDOOR_FEATHER_PARMS},
				{zonetool::iw3::CONST_SRC_CODE_ENVMAP_PARMS, zonetool::iw4::CONST_SRC_CODE_ENVMAP_PARMS},
				{zonetool::iw3::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST, zonetool::iw4::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST},
				{zonetool::iw3::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_SCALE, zonetool::iw4::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_SCALE},
				{zonetool::iw3::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_OFFSET, zonetool::iw4::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_OFFSET},
				{zonetool::iw3::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX, zonetool::iw4::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_DEPTH_FROM_CLIP, zonetool::iw4::CONST_SRC_CODE_DEPTH_FROM_CLIP},
				{zonetool::iw3::CONST_SRC_CODE_CODE_MESH_ARG_0, zonetool::iw4::CONST_SRC_CODE_CODE_MESH_ARG_0},
				{zonetool::iw3::CONST_SRC_CODE_CODE_MESH_ARG_1, zonetool::iw4::CONST_SRC_CODE_CODE_MESH_ARG_1},
				{zonetool::iw3::CONST_SRC_CODE_BASE_LIGHTING_COORDS, zonetool::iw4::CONST_SRC_CODE_BASE_LIGHTING_COORDS},
				{zonetool::iw3::CONST_SRC_CODE_WORLD_MATRIX, zonetool::iw4::CONST_SRC_CODE_WORLD_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_WORLD_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX, zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_VIEW_MATRIX, zonetool::iw4::CONST_SRC_CODE_VIEW_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_VIEW_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_VIEW_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_TRANSPOSE_VIEW_MATRIX, zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_VIEW_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_PROJECTION_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_PROJECTION_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_TRANSPOSE_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_PROJECTION_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_TRANSPOSE_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_PROJECTION_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_WORLD_VIEW_MATRIX, zonetool::iw4::CONST_SRC_CODE_WORLD_VIEW_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX, zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_VIEW_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_VIEW_PROJECTION_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_VIEW_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_VIEW_PROJECTION_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_PROJECTION_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_WORLD_VIEW_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_WORLD_VIEW_PROJECTION_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_WORLD_VIEW_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_VIEW_PROJECTION_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0},
				{zonetool::iw3::CONST_SRC_CODE_SHADOW_LOOKUP_MATRIX, zonetool::iw4::CONST_SRC_CODE_SHADOW_LOOKUP_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_SHADOW_LOOKUP_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_SHADOW_LOOKUP_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX, zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_TRANSPOSE_SHADOW_LOOKUP_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_SHADOW_LOOKUP_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_WORLD_OUTDOOR_LOOKUP_MATRIX, zonetool::iw4::CONST_SRC_CODE_WORLD_OUTDOOR_LOOKUP_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_WORLD_OUTDOOR_LOOKUP_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_OUTDOOR_LOOKUP_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX, zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX},
				{zonetool::iw3::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX, zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX},
			};

			const std::unordered_map<unsigned int, unsigned int> code_textures =
			{
				{zonetool::iw3::TEXTURE_SRC_CODE_BLACK, zonetool::iw4::TEXTURE_SRC_CODE_BLACK},
				{zonetool::iw3::TEXTURE_SRC_CODE_WHITE, zonetool::iw4::TEXTURE_SRC_CODE_WHITE},
				{zonetool::iw3::TEXTURE_SRC_CODE_IDENTITY_NORMAL_MAP, zonetool::iw4::TEXTURE_SRC_CODE_IDENTITY_NORMAL_MAP},
				{zonetool::iw3::TEXTURE_SRC_CODE_MODEL_LIGHTING, zonetool::iw4::TEXTURE_SRC_CODE_MODEL_LIGHTING},
				{zonetool::iw3::TEXTURE_SRC_CODE_LIGHTMAP_PRIMARY, zonetool::iw4::TEXTURE_SRC_CODE_LIGHTMAP_PRIMARY},
				{zonetool::iw3::TEXTURE_SRC_CODE_LIGHTMAP_SECONDARY, zonetool::iw4::TEXTURE_SRC_CODE_LIGHTMAP_SECONDARY},
				{zonetool::iw3::TEXTURE_SRC_CODE_SHADOWMAP_SUN, zonetool::iw4::TEXTURE_SRC_CODE_SHADOWMAP_SUN},
				{zonetool::iw3::TEXTURE_SRC_CODE_SHADOWMAP_SPOT, zonetool::iw4::TEXTURE_SRC_CODE_SHADOWMAP_SPOT},
				{zonetool::iw3::TEXTURE_SRC_CODE_FEEDBACK, zonetool::iw4::TEXTURE_SRC_CODE_FEEDBACK},
				{zonetool::iw3::TEXTURE_SRC_CODE_RESOLVED_POST_SUN, zonetool::iw4::TEXTURE_SRC_CODE_RESOLVED_POST_SUN},
				{zonetool::iw3::TEXTURE_SRC_CODE_RESOLVED_SCENE, zonetool::iw4::TEXTURE_SRC_CODE_RESOLVED_SCENE},
				{zonetool::iw3::TEXTURE_SRC_CODE_POST_EFFECT_0, zonetool::iw4::TEXTURE_SRC_CODE_POST_EFFECT_0},
				{zonetool::iw3::TEXTURE_SRC_CODE_POST_EFFECT_1, zonetool::iw4::TEXTURE_SRC_CODE_POST_EFFECT_1},
				{zonetool::iw3::TEXTURE_SRC_CODE_LIGHT_ATTENUATION, zonetool::iw4::TEXTURE_SRC_CODE_LIGHT_ATTENUATION},
				{zonetool::iw3::TEXTURE_SRC_CODE_OUTDOOR, zonetool::iw4::TEXTURE_SRC_CODE_OUTDOOR},
				{zonetool::iw3::TEXTURE_SRC_CODE_FLOATZ, zonetool::iw4::TEXTURE_SRC_CODE_FLOATZ},
				{zonetool::iw3::TEXTURE_SRC_CODE_PROCESSED_FLOATZ, zonetool::iw4::TEXTURE_SRC_CODE_PROCESSED_FLOATZ},
				{zonetool::iw3::TEXTURE_SRC_CODE_RAW_FLOATZ, zonetool::iw4::TEXTURE_SRC_CODE_RAW_FLOATZ},
				{zonetool::iw3::TEXTURE_SRC_CODE_CASE_TEXTURE, zonetool::iw4::TEXTURE_SRC_CODE_CASE_TEXTURE},
				{zonetool::iw3::TEXTURE_SRC_CODE_CINEMATIC_Y, zonetool::iw4::TEXTURE_SRC_CODE_CINEMATIC_Y},
				{zonetool::iw3::TEXTURE_SRC_CODE_CINEMATIC_CR, zonetool::iw4::TEXTURE_SRC_CODE_CINEMATIC_CR},
				{zonetool::iw3::TEXTURE_SRC_CODE_CINEMATIC_CB, zonetool::iw4::TEXTURE_SRC_CODE_CINEMATIC_CB},
				{zonetool::iw3::TEXTURE_SRC_CODE_CINEMATIC_A, zonetool::iw4::TEXTURE_SRC_CODE_CINEMATIC_A},
				{zonetool::iw3::TEXTURE_SRC_CODE_REFLECTION_PROBE, zonetool::iw4::TEXTURE_SRC_CODE_REFLECTION_PROBE},
			};

			unsigned int find_code_value(const std::unordered_map<unsigned int, unsigned int>& values, const unsigned int value, const char* kind, const char* techset_name)
			{
				const auto iter = values.find(value);
				if (iter == values.end())
				{
					ZONETOOL_ERROR("%s %u of techset \"%s\" has no iw4 counterpart", kind, value, techset_name);
					return 0;
				}

				return iter->second;
			}

			bool is_sun_constant(const unsigned int index)
			{
				return index == zonetool::iw3::CONST_SRC_CODE_SUN_POSITION || index == zonetool::iw3::CONST_SRC_CODE_SUN_DIFFUSE || index == zonetool::iw3::CONST_SRC_CODE_SUN_SPECULAR;
			}

			bool is_sun_technique(const unsigned int type)
			{
				switch (type)
				{
				case zonetool::iw3::TECHNIQUE_LIT_SUN:
				case zonetool::iw3::TECHNIQUE_LIT_SUN_SHADOW:
				case zonetool::iw3::TECHNIQUE_LIT_INSTANCED_SUN:
				case zonetool::iw3::TECHNIQUE_LIT_INSTANCED_SUN_SHADOW:
					return true;
				default:
					return false;
				}
			}

			unsigned char convert_stream_destination(const unsigned char destination)
			{
				return destination < zonetool::iw3::STREAM_DST_TEXCOORD_0
					? destination
					: static_cast<unsigned char>(destination - zonetool::iw3::STREAM_DST_TEXCOORD_0 + zonetool::iw4::STREAM_DST_TEXCOORD_0);
			}

			std::string get_vertex_decl_name(const zonetool::iw3::MaterialVertexDeclaration* asset)
			{
				static constexpr const char* source_names[] = {"p", "c", "t0", "n", "t", "t1", "t2", "n0", "n1"};
				static constexpr const char* destination_names[] = {"p", "n", "c0", "c1", "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7"};

				std::string name;
				for (auto i = 0; i < asset->streamCount; i++)
				{
					name += source_names[asset->routing.data[i].source];
					name += destination_names[asset->routing.data[i].dest];
				}

				return name;
			}

			zonetool::iw4::VertexDecl* convert_vertex_decl(zonetool::iw3::MaterialVertexDeclaration* asset, x86::allocator& allocator)
			{
				if (!asset)
				{
					return nullptr;
				}

				const auto new_asset = allocator.allocate<zonetool::iw4::VertexDecl>();
				new_asset->name = allocator.duplicate_string(get_vertex_decl_name(asset));
				new_asset->streamCount = static_cast<char>(asset->streamCount);
				COPY_VALUE(hasOptionalSource);
				for (auto i = 0; i < asset->streamCount; i++)
				{
					new_asset->streams[i].source = static_cast<char>(asset->routing.data[i].source);
					new_asset->streams[i].dest = static_cast<char>(convert_stream_destination(asset->routing.data[i].dest));
				}

				return new_asset;
			}

			template <typename T, typename S>
			T* convert_shader(S* asset, x86::allocator& allocator)
			{
				if (!asset)
				{
					return nullptr;
				}

				const auto new_asset = allocator.allocate<T>();
				COPY_POINTER_RAW(name);
				new_asset->bytecode.value = asset->prog.loadDef.program.value;
				new_asset->codeLen = static_cast<short>(asset->prog.loadDef.programSize);
				return new_asset;
			}

			void convert_argument(const zonetool::iw3::MaterialShaderArgument& asset, zonetool::iw4::ShaderArgumentDef& new_asset, const bool sun_technique, const char* techset_name, x86::allocator& allocator)
			{
				static_assert(static_cast<int>(zonetool::iw3::MTL_ARG_COUNT) == static_cast<int>(zonetool::iw4::MTL_ARG_COUNT));
				new_asset.type = static_cast<short>(asset.type);
				new_asset.dest = static_cast<short>(asset.dest);

				switch (asset.type)
				{
				case zonetool::iw3::MTL_ARG_LITERAL_VERTEX_CONST:
				case zonetool::iw3::MTL_ARG_LITERAL_PIXEL_CONST:
					new_asset.u.literalConst.value = asset.u.literalConst.value;
					break;
				case zonetool::iw3::MTL_ARG_CODE_VERTEX_CONST:
				case zonetool::iw3::MTL_ARG_CODE_PIXEL_CONST:
					if (is_sun_constant(asset.u.codeConst.index) && !sun_technique)
					{
						new_asset.type = zonetool::iw4::MTL_ARG_LITERAL_PIXEL_CONST; // iw4 has no sun term here
						new_asset.u.literalConst = allocator.allocate<float>(4);
						break;
					}

					new_asset.u.codeConst.index = static_cast<unsigned short>(find_code_value(code_constants, asset.u.codeConst.index, "code constant", techset_name));
					new_asset.u.codeConst.firstRow = static_cast<char>(asset.u.codeConst.firstRow);
					new_asset.u.codeConst.rowCount = static_cast<char>(asset.u.codeConst.rowCount);
					break;
				case zonetool::iw3::MTL_ARG_CODE_PIXEL_SAMPLER:
					new_asset.u.codeSampler = find_code_value(code_textures, asset.u.codeSampler, "code texture", techset_name);
					break;
				default:
					new_asset.u.nameHash = asset.u.nameHash;
					break;
				}
			}

			void sort_arguments(zonetool::iw4::ShaderArgumentDef* args, const int count)
			{
				std::stable_sort(args, args + count, [](const auto& a, const auto& b)
				{
					return a.type < b.type;
				});
			}

			void convert_pass(zonetool::iw3::MaterialPass& asset, zonetool::iw4::MaterialPass& new_asset, const bool sun_technique, const char* techset_name, x86::allocator& allocator)
			{
				new_asset.vertexDecl = convert_vertex_decl(asset.vertexDecl.get(), allocator);
				new_asset.vertexShader = convert_shader<zonetool::iw4::VertexShader>(asset.vertexShader.get(), allocator);
				new_asset.pixelShader = convert_shader<zonetool::iw4::PixelShader>(asset.pixelShader.get(), allocator);
				new_asset.perPrimArgCount = asset.perPrimArgCount;
				new_asset.perObjArgCount = asset.perObjArgCount;
				new_asset.stableArgCount = asset.stableArgCount;
				new_asset.customSamplerFlags = asset.customSamplerFlags;

				const auto count = asset.perPrimArgCount + asset.perObjArgCount + asset.stableArgCount;
				if (!asset.args || !count)
				{
					return;
				}

				const auto args = allocator.allocate<zonetool::iw4::ShaderArgumentDef>(count);
				for (auto i = 0; i < count; i++)
				{
					convert_argument(asset.args.get()[i], args[i], sun_technique, techset_name, allocator);
				}

				sort_arguments(args, asset.perPrimArgCount);
				sort_arguments(args + asset.perPrimArgCount, asset.perObjArgCount);
				sort_arguments(args + asset.perPrimArgCount + asset.perObjArgCount, asset.stableArgCount);
				new_asset.argumentDef = args;
			}

			zonetool::iw4::MaterialTechnique* convert_technique(zonetool::iw3::MaterialTechnique* asset, const bool sun_technique, const char* techset_name, x86::allocator& allocator)
			{
				const auto pass_count = asset->passCount;
				const auto size = offsetof(zonetool::iw4::MaterialTechnique, pass) + sizeof(zonetool::iw4::MaterialPass) * pass_count;
				const auto new_asset = allocator.manual_allocate<zonetool::iw4::MaterialTechnique>(size);
				new_asset->hdr.name = sun_technique ? allocator.duplicate_string(std::format("{}_lit_sun", asset->name.get())) : asset->name.get();
				new_asset->hdr.flags = asset->flags;
				new_asset->hdr.passCount = pass_count;

				for (auto i = 0; i < pass_count; i++)
				{
					convert_pass(asset->passArray[i], new_asset->pass[i], sun_technique, techset_name, allocator);
				}

				return new_asset;
			}
		}

		bool uses_sun(const zonetool::iw3::MaterialTechnique* asset)
		{
			for (auto i = 0; i < asset->passCount; i++)
			{
				const auto& pass = asset->passArray[i];
				const auto count = pass.perPrimArgCount + pass.perObjArgCount + pass.stableArgCount;
				for (auto j = 0; j < count; j++)
				{
					const auto& argument = pass.args[j];
					const auto is_code_constant = argument.type == zonetool::iw3::MTL_ARG_CODE_VERTEX_CONST || argument.type == zonetool::iw3::MTL_ARG_CODE_PIXEL_CONST;
					if (is_code_constant && is_sun_constant(argument.u.codeConst.index))
					{
						return true;
					}
				}
			}

			return false;
		}

		void convert_state_bits_entry(const unsigned char* source, unsigned char* target)
		{
			for (auto i = 0u; i < zonetool::iw4::TECHNIQUE_COUNT; i++)
			{
				const auto iter = technique_sources.find(i);
				target[i] = iter == technique_sources.end() ? 0xFF : source[iter->second];
			}
		}

		zonetool::iw4::MaterialTechniqueSet* convert(zonetool::iw3::MaterialTechniqueSet* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw4::MaterialTechniqueSet>();
			COPY_POINTER_RAW(name);
			new_asset->worldVertFormat = static_cast<unsigned char>(asset->worldVertFormat);

			std::map<std::pair<zonetool::iw3::MaterialTechnique*, bool>, zonetool::iw4::MaterialTechnique*> techniques;
			for (auto i = 0u; i < zonetool::iw4::TECHNIQUE_COUNT; i++)
			{
				const auto iter = technique_sources.find(i);
				const auto technique = iter == technique_sources.end() ? nullptr : asset->techniques[iter->second].get();
				if (!technique)
				{
					continue;
				}

				const auto sun_technique = is_sun_technique(iter->second) && uses_sun(technique);
				auto& new_technique = techniques[{technique, sun_technique}];
				if (!new_technique)
				{
					new_technique = convert_technique(technique, sun_technique, asset->name.get(), allocator);
				}

				new_asset->techniques[i] = new_technique;
			}

			if (asset->remappedTechniqueSet)
			{
				new_asset->remappedTechniques = convert(asset->remappedTechniqueSet.get(), allocator);
			}

			return new_asset;
		}
	}
}
