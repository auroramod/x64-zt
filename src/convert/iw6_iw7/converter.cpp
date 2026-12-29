#include <std_include.hpp>
#include "converter.hpp"

#include <game.hpp>

namespace zonetool::convert::iw6_iw7
{
	namespace
	{
		namespace source = zonetool::iw6;
		namespace target = zonetool::iw6::converter::iw7;

		void dump_asset(const std::int32_t type, void* header)
		{
			target::h1_stage::dump(type, header);
		}

		void setup(const std::filesystem::path& target_game_path)
		{
			target::h1_stage::setup(target_game_path);
		}

		void finish(const std::string& zone_name)
		{
			target::h1_stage::finish(zone_name);
			target::gfximage::clear();
		}

		std::vector<std::string> required_zones(const std::string&)
		{
			return {"code_post_gfx_mp", "techsets_code_post_gfx_mp", "techsets_common_core_mp", "common_core_mp", "common_mp", "eng_common_mp", "eng_patch_common_mp"};
		}
	}

	const converter& definition()
	{
		static const converter iw6_iw7
		{
			.source = "iw6",
			.target = "iw7",
			.dump_asset = dump_asset,
			.setup = setup,
			.finish = finish,
			.required_zones = required_zones,
		};

		return iw6_iw7;
	}
}
