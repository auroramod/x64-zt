#include <std_include.hpp>

#include "../include.hpp"
#include "techset.hpp"

namespace zonetool::iw4::converter::iw5
{
	namespace techset
	{
		namespace
		{
			const std::unordered_map<unsigned int, unsigned int> technique_sources =
			{
				{zonetool::iw5::TECHNIQUE_DEPTH_PREPASS, zonetool::iw4::TECHNIQUE_DEPTH_PREPASS},
				{zonetool::iw5::TECHNIQUE_BUILD_FLOAT_Z, zonetool::iw4::TECHNIQUE_BUILD_FLOAT_Z},
				{zonetool::iw5::TECHNIQUE_BUILD_SHADOWMAP_DEPTH, zonetool::iw4::TECHNIQUE_BUILD_SHADOWMAP_DEPTH},
				{zonetool::iw5::TECHNIQUE_BUILD_SHADOWMAP_COLOR, zonetool::iw4::TECHNIQUE_BUILD_SHADOWMAP_COLOR},
				{zonetool::iw5::TECHNIQUE_UNLIT, zonetool::iw4::TECHNIQUE_UNLIT},
				{zonetool::iw5::TECHNIQUE_EMISSIVE, zonetool::iw4::TECHNIQUE_EMISSIVE},
				{zonetool::iw5::TECHNIQUE_EMISSIVE_DFOG, zonetool::iw4::TECHNIQUE_EMISSIVE_DFOG},
				{zonetool::iw5::TECHNIQUE_EMISSIVE_SHADOW, zonetool::iw4::TECHNIQUE_EMISSIVE_SHADOW},
				{zonetool::iw5::TECHNIQUE_EMISSIVE_SHADOW_DFOG, zonetool::iw4::TECHNIQUE_EMISSIVE_SHADOW_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT, zonetool::iw4::TECHNIQUE_LIT},
				{zonetool::iw5::TECHNIQUE_LIT_DFOG, zonetool::iw4::TECHNIQUE_LIT_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_SUN, zonetool::iw4::TECHNIQUE_LIT_SUN},
				{zonetool::iw5::TECHNIQUE_LIT_SUN_DFOG, zonetool::iw4::TECHNIQUE_LIT_SUN_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_SUN_SHADOW, zonetool::iw4::TECHNIQUE_LIT_SUN_SHADOW},
				{zonetool::iw5::TECHNIQUE_LIT_SUN_SHADOW_DFOG, zonetool::iw4::TECHNIQUE_LIT_SUN_SHADOW_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_SPOT, zonetool::iw4::TECHNIQUE_LIT_SPOT},
				{zonetool::iw5::TECHNIQUE_LIT_SPOT_DFOG, zonetool::iw4::TECHNIQUE_LIT_SPOT_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_SPOT_SHADOW, zonetool::iw4::TECHNIQUE_LIT_SPOT_SHADOW},
				{zonetool::iw5::TECHNIQUE_LIT_SPOT_SHADOW_DFOG, zonetool::iw4::TECHNIQUE_LIT_SPOT_SHADOW_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS, zonetool::iw4::TECHNIQUE_LIT_SPOT_SHADOW},
				{zonetool::iw5::TECHNIQUE_LIT_SPOT_SHADOW_CUCOLORIS_DFOG, zonetool::iw4::TECHNIQUE_LIT_SPOT_SHADOW},
				{zonetool::iw5::TECHNIQUE_LIT_OMNI, zonetool::iw4::TECHNIQUE_LIT_OMNI},
				{zonetool::iw5::TECHNIQUE_LIT_OMNI_DFOG, zonetool::iw4::TECHNIQUE_LIT_OMNI_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_OMNI_SHADOW, zonetool::iw4::TECHNIQUE_LIT_OMNI_SHADOW},
				{zonetool::iw5::TECHNIQUE_LIT_OMNI_SHADOW_DFOG, zonetool::iw4::TECHNIQUE_LIT_OMNI_SHADOW_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED, zonetool::iw4::TECHNIQUE_LIT_INSTANCED},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_DFOG, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_SUN, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SUN},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_SUN_DFOG, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SUN_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_SUN_SHADOW, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SUN_SHADOW},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_SUN_SHADOW_DFOG, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SUN_SHADOW_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_SPOT, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SPOT},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_SPOT_DFOG, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SPOT_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW_DFOG, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW_CUCOLORIS, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW_CUCOLORIS_DFOG, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_SPOT_SHADOW},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_OMNI, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_OMNI},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_OMNI_DFOG, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_OMNI_DFOG},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_OMNI_SHADOW, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_OMNI_SHADOW},
				{zonetool::iw5::TECHNIQUE_LIT_INSTANCED_OMNI_SHADOW_DFOG, zonetool::iw4::TECHNIQUE_LIT_INSTANCED_OMNI_SHADOW_DFOG},
				{zonetool::iw5::TECHNIQUE_LIGHT_SPOT, zonetool::iw4::TECHNIQUE_LIGHT_SPOT},
				{zonetool::iw5::TECHNIQUE_LIGHT_OMNI, zonetool::iw4::TECHNIQUE_LIGHT_OMNI},
				{zonetool::iw5::TECHNIQUE_LIGHT_SPOT_SHADOW, zonetool::iw4::TECHNIQUE_LIGHT_SPOT_SHADOW},
				{zonetool::iw5::TECHNIQUE_LIGHT_SPOT_SHADOW_CUCOLORIS, zonetool::iw4::TECHNIQUE_LIGHT_SPOT_SHADOW},
				{zonetool::iw5::TECHNIQUE_FAKELIGHT_NORMAL, zonetool::iw4::TECHNIQUE_FAKELIGHT_NORMAL},
				{zonetool::iw5::TECHNIQUE_FAKELIGHT_VIEW, zonetool::iw4::TECHNIQUE_FAKELIGHT_VIEW},
				{zonetool::iw5::TECHNIQUE_SUNLIGHT_PREVIEW, zonetool::iw4::TECHNIQUE_SUNLIGHT_PREVIEW},
				{zonetool::iw5::TECHNIQUE_CASE_TEXTURE, zonetool::iw4::TECHNIQUE_CASE_TEXTURE},
				{zonetool::iw5::TECHNIQUE_WIREFRAME_SOLID, zonetool::iw4::TECHNIQUE_WIREFRAME_SOLID},
				{zonetool::iw5::TECHNIQUE_WIREFRAME_SHADED, zonetool::iw4::TECHNIQUE_WIREFRAME_SHADED},
				{zonetool::iw5::TECHNIQUE_DEBUG_BUMPMAP, zonetool::iw4::TECHNIQUE_DEBUG_BUMPMAP},
				{zonetool::iw5::TECHNIQUE_DEBUG_BUMPMAP_INSTANCED, zonetool::iw4::TECHNIQUE_DEBUG_BUMPMAP_INSTANCED},
			};

			const std::unordered_map<unsigned int, unsigned int> code_constants =
			{
				{zonetool::iw4::CONST_SRC_CODE_LIGHT_POSITION, zonetool::iw5::CONST_SRC_CODE_LIGHT_POSITION},
				{zonetool::iw4::CONST_SRC_CODE_LIGHT_DIFFUSE, zonetool::iw5::CONST_SRC_CODE_LIGHT_DIFFUSE},
				{zonetool::iw4::CONST_SRC_CODE_LIGHT_SPECULAR, zonetool::iw5::CONST_SRC_CODE_LIGHT_SPECULAR},
				{zonetool::iw4::CONST_SRC_CODE_LIGHT_SPOTDIR, zonetool::iw5::CONST_SRC_CODE_LIGHT_SPOTDIR},
				{zonetool::iw4::CONST_SRC_CODE_LIGHT_SPOTFACTORS, zonetool::iw5::CONST_SRC_CODE_LIGHT_SPOTFACTORS},
				{zonetool::iw4::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT, zonetool::iw5::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT},
				{zonetool::iw4::CONST_SRC_CODE_PARTICLE_CLOUD_COLOR, zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_COLOR},
				{zonetool::iw4::CONST_SRC_CODE_GAMETIME, zonetool::iw5::CONST_SRC_CODE_GAMETIME},
				{zonetool::iw4::CONST_SRC_CODE_PIXEL_COST_FRACS, zonetool::iw5::CONST_SRC_CODE_PIXEL_COST_FRACS},
				{zonetool::iw4::CONST_SRC_CODE_PIXEL_COST_DECODE, zonetool::iw5::CONST_SRC_CODE_PIXEL_COST_DECODE},
				{zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_0, zonetool::iw5::CONST_SRC_CODE_FILTER_TAP_0},
				{zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_1, zonetool::iw5::CONST_SRC_CODE_FILTER_TAP_1},
				{zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_2, zonetool::iw5::CONST_SRC_CODE_FILTER_TAP_2},
				{zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_3, zonetool::iw5::CONST_SRC_CODE_FILTER_TAP_3},
				{zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_4, zonetool::iw5::CONST_SRC_CODE_FILTER_TAP_4},
				{zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_5, zonetool::iw5::CONST_SRC_CODE_FILTER_TAP_5},
				{zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_6, zonetool::iw5::CONST_SRC_CODE_FILTER_TAP_6},
				{zonetool::iw4::CONST_SRC_CODE_FILTER_TAP_7, zonetool::iw5::CONST_SRC_CODE_FILTER_TAP_7},
				{zonetool::iw4::CONST_SRC_CODE_COLOR_MATRIX_R, zonetool::iw5::CONST_SRC_CODE_COLOR_MATRIX_R},
				{zonetool::iw4::CONST_SRC_CODE_COLOR_MATRIX_G, zonetool::iw5::CONST_SRC_CODE_COLOR_MATRIX_G},
				{zonetool::iw4::CONST_SRC_CODE_COLOR_MATRIX_B, zonetool::iw5::CONST_SRC_CODE_COLOR_MATRIX_B},
				{zonetool::iw4::CONST_SRC_CODE_SHADOWMAP_POLYGON_OFFSET, zonetool::iw5::CONST_SRC_CODE_SHADOWMAP_POLYGON_OFFSET},
				{zonetool::iw4::CONST_SRC_CODE_RENDER_TARGET_SIZE, zonetool::iw5::CONST_SRC_CODE_RENDER_TARGET_SIZE},
				{zonetool::iw4::CONST_SRC_CODE_DOF_EQUATION_VIEWMODEL_AND_FAR_BLUR, zonetool::iw5::CONST_SRC_CODE_DOF_EQUATION_VIEWMODEL_AND_FAR_BLUR},
				{zonetool::iw4::CONST_SRC_CODE_DOF_EQUATION_SCENE, zonetool::iw5::CONST_SRC_CODE_DOF_EQUATION_SCENE},
				{zonetool::iw4::CONST_SRC_CODE_DOF_LERP_SCALE, zonetool::iw5::CONST_SRC_CODE_DOF_LERP_SCALE},
				{zonetool::iw4::CONST_SRC_CODE_DOF_LERP_BIAS, zonetool::iw5::CONST_SRC_CODE_DOF_LERP_BIAS},
				{zonetool::iw4::CONST_SRC_CODE_DOF_ROW_DELTA, zonetool::iw5::CONST_SRC_CODE_DOF_ROW_DELTA},
				{zonetool::iw4::CONST_SRC_CODE_MOTION_MATRIX_X, zonetool::iw5::CONST_SRC_CODE_MOTION_MATRIX_X},
				{zonetool::iw4::CONST_SRC_CODE_MOTION_MATRIX_Y, zonetool::iw5::CONST_SRC_CODE_MOTION_MATRIX_Y},
				{zonetool::iw4::CONST_SRC_CODE_MOTION_MATRIX_W, zonetool::iw5::CONST_SRC_CODE_MOTION_MATRIX_W},
				{zonetool::iw4::CONST_SRC_CODE_SHADOWMAP_SWITCH_PARTITION, zonetool::iw5::CONST_SRC_CODE_SHADOWMAP_SWITCH_PARTITION},
				{zonetool::iw4::CONST_SRC_CODE_SHADOWMAP_SCALE, zonetool::iw5::CONST_SRC_CODE_SHADOWMAP_SCALE},
				{zonetool::iw4::CONST_SRC_CODE_ZNEAR, zonetool::iw5::CONST_SRC_CODE_ZNEAR},
				{zonetool::iw4::CONST_SRC_CODE_LIGHTING_LOOKUP_SCALE, zonetool::iw5::CONST_SRC_CODE_LIGHTING_LOOKUP_SCALE},
				{zonetool::iw4::CONST_SRC_CODE_DEBUG_BUMPMAP, zonetool::iw5::CONST_SRC_CODE_DEBUG_BUMPMAP},
				{zonetool::iw4::CONST_SRC_CODE_MATERIAL_COLOR, zonetool::iw5::CONST_SRC_CODE_MATERIAL_COLOR},
				{zonetool::iw4::CONST_SRC_CODE_FOG, zonetool::iw5::CONST_SRC_CODE_FOG},
				{zonetool::iw4::CONST_SRC_CODE_FOG_COLOR_LINEAR, zonetool::iw5::CONST_SRC_CODE_FOG_COLOR_LINEAR},
				{zonetool::iw4::CONST_SRC_CODE_FOG_COLOR_GAMMA, zonetool::iw5::CONST_SRC_CODE_FOG_COLOR_GAMMA},
				{zonetool::iw4::CONST_SRC_CODE_FOG_SUN_CONSTS, zonetool::iw5::CONST_SRC_CODE_FOG_SUN_CONSTS},
				{zonetool::iw4::CONST_SRC_CODE_FOG_SUN_COLOR_LINEAR, zonetool::iw5::CONST_SRC_CODE_FOG_SUN_COLOR_LINEAR},
				{zonetool::iw4::CONST_SRC_CODE_FOG_SUN_COLOR_GAMMA, zonetool::iw5::CONST_SRC_CODE_FOG_SUN_COLOR_GAMMA},
				{zonetool::iw4::CONST_SRC_CODE_FOG_SUN_DIR, zonetool::iw5::CONST_SRC_CODE_FOG_SUN_DIR},
				{zonetool::iw4::CONST_SRC_CODE_GLOW_SETUP, zonetool::iw5::CONST_SRC_CODE_GLOW_SETUP},
				{zonetool::iw4::CONST_SRC_CODE_GLOW_APPLY, zonetool::iw5::CONST_SRC_CODE_GLOW_APPLY},
				{zonetool::iw4::CONST_SRC_CODE_COLOR_BIAS, zonetool::iw5::CONST_SRC_CODE_COLOR_BIAS},
				{zonetool::iw4::CONST_SRC_CODE_COLOR_TINT_BASE, zonetool::iw5::CONST_SRC_CODE_COLOR_TINT_BASE},
				{zonetool::iw4::CONST_SRC_CODE_COLOR_TINT_DELTA, zonetool::iw5::CONST_SRC_CODE_COLOR_TINT_DELTA},
				{zonetool::iw4::CONST_SRC_CODE_COLOR_TINT_QUADRATIC_DELTA, zonetool::iw5::CONST_SRC_CODE_COLOR_TINT_QUADRATIC_DELTA},
				{zonetool::iw4::CONST_SRC_CODE_OUTDOOR_FEATHER_PARMS, zonetool::iw5::CONST_SRC_CODE_OUTDOOR_FEATHER_PARMS},
				{zonetool::iw4::CONST_SRC_CODE_ENVMAP_PARMS, zonetool::iw5::CONST_SRC_CODE_ENVMAP_PARMS},
				{zonetool::iw4::CONST_SRC_CODE_SUN_SHADOWMAP_PIXEL_ADJUST, zonetool::iw5::CONST_SRC_CODE_SUN_SHADOWMAP_PIXEL_ADJUST},
				{zonetool::iw4::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST, zonetool::iw5::CONST_SRC_CODE_SPOT_SHADOWMAP_PIXEL_ADJUST},
				{zonetool::iw4::CONST_SRC_CODE_COMPOSITE_FX_DISTORTION, zonetool::iw5::CONST_SRC_CODE_COMPOSITE_FX_DISTORTION},
				{zonetool::iw4::CONST_SRC_CODE_POSTFX_FADE_EFFECT, zonetool::iw5::CONST_SRC_CODE_POSTFX_FADE_EFFECT},
				{zonetool::iw4::CONST_SRC_CODE_VIEWPORT_DIMENSIONS, zonetool::iw5::CONST_SRC_CODE_VIEWPORT_DIMENSIONS},
				{zonetool::iw4::CONST_SRC_CODE_FRAMEBUFFER_READ, zonetool::iw5::CONST_SRC_CODE_FRAMEBUFFER_READ},
				{zonetool::iw4::CONST_SRC_CODE_BASE_LIGHTING_COORDS, zonetool::iw5::CONST_SRC_CODE_BASE_LIGHTING_COORDS},
				{zonetool::iw4::CONST_SRC_CODE_LIGHT_PROBE_AMBIENT, zonetool::iw5::CONST_SRC_CODE_LIGHT_PROBE_AMBIENT},
				{zonetool::iw4::CONST_SRC_CODE_NEARPLANE_ORG, zonetool::iw5::CONST_SRC_CODE_NEARPLANE_ORG},
				{zonetool::iw4::CONST_SRC_CODE_NEARPLANE_DX, zonetool::iw5::CONST_SRC_CODE_NEARPLANE_DX},
				{zonetool::iw4::CONST_SRC_CODE_NEARPLANE_DY, zonetool::iw5::CONST_SRC_CODE_NEARPLANE_DY},
				{zonetool::iw4::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_SCALE, zonetool::iw5::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_SCALE},
				{zonetool::iw4::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_OFFSET, zonetool::iw5::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_OFFSET},
				{zonetool::iw4::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX0, zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX1, zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX2, zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR0, zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR0},
				{zonetool::iw4::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR1, zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR1},
				{zonetool::iw4::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR2, zonetool::iw5::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR2},
				{zonetool::iw4::CONST_SRC_CODE_PARTICLE_FOUNTAIN_PARM0, zonetool::iw5::CONST_SRC_CODE_PARTICLE_FOUNTAIN_PARM0},
				{zonetool::iw4::CONST_SRC_CODE_PARTICLE_FOUNTAIN_PARM1, zonetool::iw5::CONST_SRC_CODE_PARTICLE_FOUNTAIN_PARM1},
				{zonetool::iw4::CONST_SRC_CODE_DEPTH_FROM_CLIP, zonetool::iw5::CONST_SRC_CODE_DEPTH_FROM_CLIP},
				{zonetool::iw4::CONST_SRC_CODE_CODE_MESH_ARG_0, zonetool::iw5::CONST_SRC_CODE_CODE_MESH_ARG_0},
				{zonetool::iw4::CONST_SRC_CODE_CODE_MESH_ARG_1, zonetool::iw5::CONST_SRC_CODE_CODE_MESH_ARG_1},
				{zonetool::iw4::CONST_SRC_CODE_VIEW_MATRIX, zonetool::iw5::CONST_SRC_CODE_VIEW_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_VIEW_MATRIX, zonetool::iw5::CONST_SRC_CODE_INVERSE_VIEW_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_VIEW_MATRIX, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_VIEW_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_MATRIX, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_PROJECTION_MATRIX, zonetool::iw5::CONST_SRC_CODE_PROJECTION_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_PROJECTION_MATRIX, zonetool::iw5::CONST_SRC_CODE_INVERSE_PROJECTION_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_PROJECTION_MATRIX, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_PROJECTION_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_PROJECTION_MATRIX, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_PROJECTION_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_VIEW_PROJECTION_MATRIX, zonetool::iw5::CONST_SRC_CODE_VIEW_PROJECTION_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_VIEW_PROJECTION_MATRIX, zonetool::iw5::CONST_SRC_CODE_INVERSE_VIEW_PROJECTION_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_PROJECTION_MATRIX, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_PROJECTION_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_SHADOW_LOOKUP_MATRIX, zonetool::iw5::CONST_SRC_CODE_SHADOW_LOOKUP_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_SHADOW_LOOKUP_MATRIX, zonetool::iw5::CONST_SRC_CODE_INVERSE_SHADOW_LOOKUP_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_SHADOW_LOOKUP_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_SHADOW_LOOKUP_MATRIX, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_SHADOW_LOOKUP_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_WORLD_OUTDOOR_LOOKUP_MATRIX, zonetool::iw5::CONST_SRC_CODE_WORLD_OUTDOOR_LOOKUP_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_OUTDOOR_LOOKUP_MATRIX, zonetool::iw5::CONST_SRC_CODE_INVERSE_WORLD_OUTDOOR_LOOKUP_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX},
				{zonetool::iw4::CONST_SRC_CODE_WORLD_MATRIX0, zonetool::iw5::CONST_SRC_CODE_WORLD_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_MATRIX0, zonetool::iw5::CONST_SRC_CODE_INVERSE_WORLD_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_MATRIX0, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_WORLD_VIEW_MATRIX0, zonetool::iw5::CONST_SRC_CODE_WORLD_VIEW_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX0, zonetool::iw5::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX0, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX0, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_WORLD_VIEW_PROJECTION_MATRIX0, zonetool::iw5::CONST_SRC_CODE_WORLD_VIEW_PROJECTION_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_VIEW_PROJECTION_MATRIX0, zonetool::iw5::CONST_SRC_CODE_INVERSE_WORLD_VIEW_PROJECTION_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0},
				{zonetool::iw4::CONST_SRC_CODE_WORLD_MATRIX1, zonetool::iw5::CONST_SRC_CODE_WORLD_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_MATRIX1, zonetool::iw5::CONST_SRC_CODE_INVERSE_WORLD_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX1, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_MATRIX1, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_WORLD_VIEW_MATRIX1, zonetool::iw5::CONST_SRC_CODE_WORLD_VIEW_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX1, zonetool::iw5::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX1, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX1, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_WORLD_VIEW_PROJECTION_MATRIX1, zonetool::iw5::CONST_SRC_CODE_WORLD_VIEW_PROJECTION_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_VIEW_PROJECTION_MATRIX1, zonetool::iw5::CONST_SRC_CODE_INVERSE_WORLD_VIEW_PROJECTION_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX1, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX1, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX1},
				{zonetool::iw4::CONST_SRC_CODE_WORLD_MATRIX2, zonetool::iw5::CONST_SRC_CODE_WORLD_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_MATRIX2, zonetool::iw5::CONST_SRC_CODE_INVERSE_WORLD_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX2, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_MATRIX2, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_WORLD_VIEW_MATRIX2, zonetool::iw5::CONST_SRC_CODE_WORLD_VIEW_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX2, zonetool::iw5::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX2, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX2, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_WORLD_VIEW_PROJECTION_MATRIX2, zonetool::iw5::CONST_SRC_CODE_WORLD_VIEW_PROJECTION_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_WORLD_VIEW_PROJECTION_MATRIX2, zonetool::iw5::CONST_SRC_CODE_INVERSE_WORLD_VIEW_PROJECTION_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX2, zonetool::iw5::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX2},
				{zonetool::iw4::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX2, zonetool::iw5::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX2},
			};

			const std::unordered_map<unsigned int, unsigned int> code_textures =
			{
				{zonetool::iw4::TEXTURE_SRC_CODE_BLACK, zonetool::iw5::TEXTURE_SRC_CODE_BLACK},
				{zonetool::iw4::TEXTURE_SRC_CODE_WHITE, zonetool::iw5::TEXTURE_SRC_CODE_WHITE},
				{zonetool::iw4::TEXTURE_SRC_CODE_IDENTITY_NORMAL_MAP, zonetool::iw5::TEXTURE_SRC_CODE_IDENTITY_NORMAL_MAP},
				{zonetool::iw4::TEXTURE_SRC_CODE_MODEL_LIGHTING, zonetool::iw5::TEXTURE_SRC_CODE_MODEL_LIGHTING},
				{zonetool::iw4::TEXTURE_SRC_CODE_LIGHTMAP_PRIMARY, zonetool::iw5::TEXTURE_SRC_CODE_LIGHTMAP_PRIMARY},
				{zonetool::iw4::TEXTURE_SRC_CODE_LIGHTMAP_SECONDARY, zonetool::iw5::TEXTURE_SRC_CODE_LIGHTMAP_SECONDARY},
				{zonetool::iw4::TEXTURE_SRC_CODE_SHADOWMAP_SUN, zonetool::iw5::TEXTURE_SRC_CODE_SHADOWMAP_SUN},
				{zonetool::iw4::TEXTURE_SRC_CODE_SHADOWMAP_SPOT, zonetool::iw5::TEXTURE_SRC_CODE_SHADOWMAP_SPOT},
				{zonetool::iw4::TEXTURE_SRC_CODE_FEEDBACK, zonetool::iw5::TEXTURE_SRC_CODE_FEEDBACK},
				{zonetool::iw4::TEXTURE_SRC_CODE_RESOLVED_POST_SUN, zonetool::iw5::TEXTURE_SRC_CODE_RESOLVED_POST_SUN},
				{zonetool::iw4::TEXTURE_SRC_CODE_RESOLVED_SCENE, zonetool::iw5::TEXTURE_SRC_CODE_RESOLVED_SCENE},
				{zonetool::iw4::TEXTURE_SRC_CODE_POST_EFFECT_0, zonetool::iw5::TEXTURE_SRC_CODE_POST_EFFECT_0},
				{zonetool::iw4::TEXTURE_SRC_CODE_POST_EFFECT_1, zonetool::iw5::TEXTURE_SRC_CODE_POST_EFFECT_1},
				{zonetool::iw4::TEXTURE_SRC_CODE_LIGHT_ATTENUATION, zonetool::iw5::TEXTURE_SRC_CODE_LIGHT_ATTENUATION},
				{zonetool::iw4::TEXTURE_SRC_CODE_OUTDOOR, zonetool::iw5::TEXTURE_SRC_CODE_OUTDOOR},
				{zonetool::iw4::TEXTURE_SRC_CODE_FLOATZ, zonetool::iw5::TEXTURE_SRC_CODE_FLOATZ},
				{zonetool::iw4::TEXTURE_SRC_CODE_PROCESSED_FLOATZ, zonetool::iw5::TEXTURE_SRC_CODE_PROCESSED_FLOATZ},
				{zonetool::iw4::TEXTURE_SRC_CODE_RAW_FLOATZ, zonetool::iw5::TEXTURE_SRC_CODE_RAW_FLOATZ},
				{zonetool::iw4::TEXTURE_SRC_CODE_HALF_PARTICLES, zonetool::iw5::TEXTURE_SRC_CODE_HALF_PARTICLES},
				{zonetool::iw4::TEXTURE_SRC_CODE_HALF_PARTICLES_Z, zonetool::iw5::TEXTURE_SRC_CODE_HALF_PARTICLES_Z},
				{zonetool::iw4::TEXTURE_SRC_CODE_CASE_TEXTURE, zonetool::iw5::TEXTURE_SRC_CODE_CASE_TEXTURE},
				{zonetool::iw4::TEXTURE_SRC_CODE_CINEMATIC_Y, zonetool::iw5::TEXTURE_SRC_CODE_CINEMATIC_Y},
				{zonetool::iw4::TEXTURE_SRC_CODE_CINEMATIC_CR, zonetool::iw5::TEXTURE_SRC_CODE_CINEMATIC_CR},
				{zonetool::iw4::TEXTURE_SRC_CODE_CINEMATIC_CB, zonetool::iw5::TEXTURE_SRC_CODE_CINEMATIC_CB},
				{zonetool::iw4::TEXTURE_SRC_CODE_CINEMATIC_A, zonetool::iw5::TEXTURE_SRC_CODE_CINEMATIC_A},
				{zonetool::iw4::TEXTURE_SRC_CODE_REFLECTION_PROBE, zonetool::iw5::TEXTURE_SRC_CODE_REFLECTION_PROBE},
				{zonetool::iw4::TEXTURE_SRC_CODE_PIP_SCENE, zonetool::iw5::TEXTURE_SRC_CODE_PIP_SCENE},
			};

			unsigned int find_code_value(const std::unordered_map<unsigned int, unsigned int>& values, const unsigned int value, const char* kind, const char* techset_name)
			{
				const auto iter = values.find(value);
				if (iter == values.end())
				{
					ZONETOOL_ERROR("%s %u of techset \"%s\" has no iw5 counterpart", kind, value, techset_name);
					return 0;
				}

				return iter->second;
			}

			unsigned short convert_argument_type(const short type)
			{
				switch (type)
				{
				case zonetool::iw4::MTL_ARG_MATERIAL_VERTEX_CONST: return zonetool::iw5::MTL_ARG_MATERIAL_VERTEX_CONST;
				case zonetool::iw4::MTL_ARG_LITERAL_VERTEX_CONST: return zonetool::iw5::MTL_ARG_LITERAL_VERTEX_CONST;
				case zonetool::iw4::MTL_ARG_MATERIAL_PIXEL_SAMPLER: return zonetool::iw5::MTL_ARG_MATERIAL_PIXEL_SAMPLER;
				case zonetool::iw4::MTL_ARG_CODE_VERTEX_CONST: return zonetool::iw5::MTL_ARG_CODE_VERTEX_CONST;
				case zonetool::iw4::MTL_ARG_CODE_PIXEL_SAMPLER: return zonetool::iw5::MTL_ARG_CODE_PIXEL_SAMPLER;
				case zonetool::iw4::MTL_ARG_CODE_PIXEL_CONST: return zonetool::iw5::MTL_ARG_CODE_PIXEL_CONST;
				case zonetool::iw4::MTL_ARG_MATERIAL_PIXEL_CONST: return zonetool::iw5::MTL_ARG_MATERIAL_PIXEL_CONST;
				case zonetool::iw4::MTL_ARG_LITERAL_PIXEL_CONST: return zonetool::iw5::MTL_ARG_LITERAL_PIXEL_CONST;
				default:
					throw std::runtime_error(utils::string::va("unknown iw4 shader argument type %d", type));
				}
			}

			zonetool::iw5::MaterialVertexDeclaration* convert_vertex_decl(zonetool::iw4::VertexDecl* asset, x86::allocator& allocator)
			{
				if (!asset)
				{
					return nullptr;
				}

				const auto new_asset = allocator.allocate<zonetool::iw5::MaterialVertexDeclaration>();
				COPY_POINTER_RAW(name);
				new_asset->streamCount = static_cast<unsigned char>(asset->streamCount);
				COPY_VALUE(hasOptionalSource);
				static_assert(static_cast<int>(zonetool::iw4::STREAM_DST_COUNT) == static_cast<int>(zonetool::iw5::STREAM_DST_COUNT));
				for (auto i = 0; i < asset->streamCount; i++)
				{
					new_asset->routing.data[i].source = static_cast<zonetool::iw5::MaterialStreamRoutingSource>(asset->streams[i].source);
					new_asset->routing.data[i].dest = static_cast<zonetool::iw5::MaterialStreamRoutingDestination>(asset->streams[i].dest);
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
				new_asset->prog.loadDef.program.value = asset->bytecode.value;
				new_asset->prog.loadDef.programSize = static_cast<unsigned short>(asset->codeLen);
				return new_asset;
			}

			void convert_argument(const zonetool::iw4::ShaderArgumentDef& asset, zonetool::iw5::MaterialShaderArgument& new_asset, const char* techset_name)
			{
				new_asset.type = convert_argument_type(asset.type);
				new_asset.dest = static_cast<unsigned short>(asset.dest);

				switch (asset.type)
				{
				case zonetool::iw4::MTL_ARG_LITERAL_VERTEX_CONST:
				case zonetool::iw4::MTL_ARG_LITERAL_PIXEL_CONST:
					new_asset.u.literalConst.value = asset.u.literalConst.value;
					break;
				case zonetool::iw4::MTL_ARG_CODE_VERTEX_CONST:
				case zonetool::iw4::MTL_ARG_CODE_PIXEL_CONST:
					new_asset.u.codeConst.index = static_cast<unsigned short>(find_code_value(code_constants, asset.u.codeConst.index, "code constant", techset_name));
					new_asset.u.codeConst.firstRow = static_cast<unsigned char>(asset.u.codeConst.firstRow);
					new_asset.u.codeConst.rowCount = static_cast<unsigned char>(asset.u.codeConst.rowCount);
					break;
				case zonetool::iw4::MTL_ARG_CODE_PIXEL_SAMPLER:
					new_asset.u.codeSampler = find_code_value(code_textures, asset.u.codeSampler, "code texture", techset_name);
					break;
				default:
					new_asset.u.nameHash = asset.u.nameHash;
					break;
				}
			}

			void convert_pass(zonetool::iw4::MaterialPass& asset, zonetool::iw5::MaterialPass& new_asset, const char* techset_name, x86::allocator& allocator)
			{
				new_asset.vertexDecl = convert_vertex_decl(asset.vertexDecl.get(), allocator);
				new_asset.vertexShader = convert_shader<zonetool::iw5::MaterialVertexShader>(asset.vertexShader.get(), allocator);
				new_asset.pixelShader = convert_shader<zonetool::iw5::MaterialPixelShader>(asset.pixelShader.get(), allocator);
				new_asset.perPrimArgCount = static_cast<unsigned char>(asset.perPrimArgCount);
				new_asset.perObjArgCount = static_cast<unsigned char>(asset.perObjArgCount);
				new_asset.stableArgCount = static_cast<unsigned char>(asset.stableArgCount);
				new_asset.customSamplerFlags = static_cast<unsigned char>(asset.customSamplerFlags);

				const auto count = asset.perPrimArgCount + asset.perObjArgCount + asset.stableArgCount;
				if (!asset.argumentDef || !count)
				{
					return;
				}

				const auto args = allocator.allocate<zonetool::iw5::MaterialShaderArgument>(count);
				for (auto i = 0; i < count; i++)
				{
					convert_argument(asset.argumentDef.get()[i], args[i], techset_name);
				}

				new_asset.args = args;
			}

			zonetool::iw5::MaterialTechnique* convert_technique(zonetool::iw4::MaterialTechnique* asset, const char* techset_name, x86::allocator& allocator)
			{
				const auto pass_count = asset->hdr.passCount;
				const auto size = offsetof(zonetool::iw5::MaterialTechnique, passArray) + sizeof(zonetool::iw5::MaterialPass) * pass_count;
				const auto new_asset = allocator.manual_allocate<zonetool::iw5::MaterialTechnique>(size);
				new_asset->name.value = asset->hdr.name.value;
				new_asset->flags = asset->hdr.flags;
				new_asset->passCount = pass_count;

				for (auto i = 0; i < pass_count; i++)
				{
					convert_pass(asset->pass[i], new_asset->passArray[i], techset_name, allocator);
				}

				return new_asset;
			}
		}

		void convert_state_bits_entry(const unsigned char* source, unsigned char* target)
		{
			for (auto i = 0u; i < zonetool::iw5::TECHNIQUE_COUNT; i++)
			{
				const auto iter = technique_sources.find(i);
				target[i] = iter == technique_sources.end() ? 0xFF : source[iter->second];
			}
		}

		zonetool::iw5::MaterialTechniqueSet* convert(zonetool::iw4::MaterialTechniqueSet* asset, x86::allocator& allocator)
		{
			const auto new_asset = allocator.allocate<zonetool::iw5::MaterialTechniqueSet>();
			COPY_POINTER_RAW(name);
			new_asset->worldVertFormat = static_cast<unsigned char>(asset->worldVertFormat);

			std::unordered_map<zonetool::iw4::MaterialTechnique*, zonetool::iw5::MaterialTechnique*> techniques;
			for (auto i = 0u; i < zonetool::iw5::TECHNIQUE_COUNT; i++)
			{
				const auto iter = technique_sources.find(i);
				const auto technique = iter == technique_sources.end() ? nullptr : asset->techniques[iter->second].get();
				if (!technique)
				{
					continue;
				}

				auto& new_technique = techniques[technique];
				if (!new_technique)
				{
					new_technique = convert_technique(technique, asset->name.get(), allocator);
				}

				new_asset->techniques[i] = new_technique;
			}

			if (asset->remappedTechniques)
			{
				new_asset->remappedTechniqueSet = convert(asset->remappedTechniques.get(), allocator);
			}

			return new_asset;
		}
	}
}
