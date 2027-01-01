#include <std_include.hpp>

#include "map.hpp"

#include <h1/assets/comworld.hpp>
#include <h1/assets/fxworld.hpp>
#include <h1/assets/glassworld.hpp>

namespace zonetool::iw8::converter::h1::map
{
	namespace
	{
		namespace target = zonetool::h1;

		constexpr auto light_scale = 1.65f; // suns of mp_shipment in H1 and IW8

		std::string map_name;

		void write_file(const std::string& name, const std::string& text)
		{
			filesystem::file file(name);
			file.open("wb");
			file.write(text);
			file.close();
			add_csv_row("rawfile", name);
		}

		void dump_glass() // TODO: convert the glass panes
		{
			const auto name = get_bsp_name();
			target::FxWorld fx_world{};
			fx_world.name = name.data();
			target::fx_world::dump(&fx_world);
			add_csv_row("fx_map", name);

			target::G_GlassData data{};
			target::GlassWorld glass_world{};
			glass_world.name = name.data();
			glass_world.g_glassData = &data;
			target::glass_world::dump(&glass_world);
			add_csv_row("glass_map", name);
		}

		void dump_script()
		{
			write_file(std::format("maps/mp/{}.gsc", map_name), std::format(
				"main()\n"
				"{{\n"
				"\tmaps\\mp\\_load::main();\n"
				"\tgame[\"attackers\"] = \"allies\";\n"
				"\tgame[\"defenders\"] = \"axis\";\n"
				"\tgame[\"allies_outfit\"] = \"urban\";\n"
				"\tgame[\"axis_outfit\"] = \"woodland\";\n"
				"}}\n"));
		}
	}

	void set_name(const std::string& name)
	{
		map_name = name;
	}

	const std::string& get_name()
	{
		return map_name;
	}

	std::string get_bsp_name()
	{
		return std::format("maps/mp/{}.d3dbsp", map_name);
	}

	void dump_lights(const source& map) // TODO: convert the spot and omni lights
	{
		target::ComPrimaryLight lights[2]{};
		if (map.com_world->primaryLightCount > 1)
		{
			const auto& sun = map.com_world->primaryLights[1];
			lights[1].type = target::GFX_LIGHT_TYPE_DIR;
			std::memcpy(lights[1].dir, sun.dir, sizeof(lights[1].dir));
			for (auto i = 0; i < 3; i++)
			{
				lights[1].color[i] = sun.colorLinearSrgb[i] * sun.intensity * light_scale;
			}
		}

		target::ComPrimaryLightEnv envs[3]{};
		envs[1].primaryLightIndices[0] = sun_light;
		envs[1].numIndices = 1;
		envs[2].primaryLightIndices[0] = no_light;
		envs[2].numIndices = 1;

		const auto name = get_bsp_name();
		target::ComWorld world{};
		world.name = name.data();
		world.isInUse = 1;
		world.primaryLightCount = static_cast<unsigned int>(std::size(lights));
		world.primaryLights = lights;
		world.primaryLightEnvCount = static_cast<unsigned int>(std::size(envs));
		world.primaryLightEnvs = envs;
		target::com_world::dump(&world);
		add_csv_row("com_map", name);
		ZONETOOL_WARNING("Map \"%s\": %u local lights are not converted", map_name.data(), map.com_world->primaryLightCount - 2);
	}

	void dump(const source& map)
	{
		const std::pair<const char*, void(*)(const source&)> steps[]
		{
			{"lights", dump_lights},
			{"world", dump_world},
			{"collision", dump_collision},
			{"entities", dump_entities},
		};
		for (const auto& [name, step] : steps)
		{
			try
			{
				step(map);
			}
			catch (const std::exception& e)
			{
				ZONETOOL_ERROR("Map \"%s\": %s stopped: %s", map_name.data(), name, e.what());
			}
		}

		dump_glass();
		dump_script();
	}
}
