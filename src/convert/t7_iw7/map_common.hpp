#pragma once

namespace zonetool::t7
{
	namespace converter::iw7::map
	{
		constexpr float bo3_light_scale = 6.572e-4f;
		constexpr float sun_diffuse_brdf_balance = 0.72f;

		inline float flare_fade(const float shown) // BO3 adds flares after its tone curve
		{
			return shown * shown;
		}

		inline float flare_light(const float shown)
		{
			return 3.664f * flare_fade(shown);
		}

		constexpr unsigned short reserved_dynents = 64;

		void angles_to_axis(const float angles[3], float axis[3][3]);

		unsigned int lighting_state();

		unsigned int main_sun_volume(const GfxWorld* world);

		const GfxConfig_FogBank* fog_bank(const GfxWorld* world);

		std::string map_name(const std::string& t7_bsp_name);

		bool zombies_map(const std::string& t7_bsp_name);

		std::string bsp_name(const std::string& t7_bsp_name);

		bool remember(XAssetType type, void* header);
		void convert_pending();
		void convert_pending_fx();
		void add_stock_techset_rows(const std::string& zone_name);
		bool is_stock_techset(const std::string& name);

		struct scene_spawn
		{
			const XModel* model = nullptr;
			XAnimParts* anim = nullptr;
			float delay_min = 0.0f;
			float delay_max = 0.0f;
		};
		scene_spawn resolve_scriptbundle_scene(const std::string& name);

		struct model_dynents
		{
			std::vector<const DynEntityDef*> props;
			std::vector<const DynEntityDef*> jointed;
		};
		model_dynents placed_dynents();
		std::vector<std::string> supercar_companions(const std::string& model_name);
	}
}
