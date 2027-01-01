#include <std_include.hpp>

#include "stock.hpp"

#include <h1/zone/loader.hpp>
#include <io/game_files.hpp>

namespace zonetool::iw8::converter::h1::stock
{
	namespace
	{
		namespace target = zonetool::h1;

		struct open_zone
		{
			std::shared_ptr<database> assets;
			std::unique_ptr<target::loaded_zone> zone;
		};

		struct found_asset
		{
			const open_zone* zone;
			void* header;
		};

		std::filesystem::path h1_folder;
		std::vector<open_zone> zones;
		std::unordered_set<std::string> dumped_shaders;

		void open_zones()
		{
			if (!zones.empty())
			{
				return;
			}

			if (h1_folder.empty())
			{
				throw std::runtime_error("H1 game folder is not set, set -target_path");
			}

			auto previous_files = game_files::exchange(game_files::open_folder(h1_folder / "zone"));
			const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });
			for (const auto* name : {"techsets_common_mp", "techsets_common_core_mp", "code_post_gfx_mp", "techsets_mp_shipment", "techsets_mp_bloc"})
			{
				const auto path = game_files::find_zone(name);
				if (!path)
				{
					throw std::runtime_error(std::format("H1 zone \"{}\" is missing", name));
				}

				auto& entry = zones.emplace_back();
				entry.assets = db_create();
				db_scope scope(*entry.assets);
				entry.zone = target::load_zone(*path);
			}
		}

		std::optional<found_asset> find(const std::int32_t type, const std::function<bool(const target::loaded_asset&)>& accept)
		{
			open_zones();
			for (const auto& zone : zones)
			{
				for (const auto& asset : zone.zone->assets)
				{
					if (asset.type == type && !asset.referenced && accept(asset))
					{
						return found_asset{&zone, asset.header};
					}
				}
			}

			return {};
		}

		void* find_named(const std::int32_t type, const std::string& name)
		{
			const auto result = find(type, [&](const target::loaded_asset& asset) { return target::get_asset_name(asset.type, asset.header) == name; });
			return result ? result->header : nullptr;
		}

		std::optional<found_asset> find_material_of(const std::string& techset)
		{
			return find(target::ASSET_TYPE_MATERIAL, [&](const target::loaded_asset& asset)
			{
				const auto* techset_handle = static_cast<const target::Material*>(asset.header)->techniqueSet;
				return techset_handle && techset_handle->name && techset_handle->name == techset;
			});
		}

		template <typename Shader, typename Dump>
		void dump_shader(const std::int32_t type, const Shader* handle, Dump&& dump)
		{
			if (!handle || !handle->name || !dumped_shaders.emplace(std::format("{},{}", type, handle->name)).second)
			{
				return;
			}

			if (auto* shader = static_cast<Shader*>(find_named(type, handle->name)))
			{
				dump(shader);
			}
		}
	}

	void set_h1_folder(const std::filesystem::path& folder)
	{
		h1_folder = folder;
	}

	const target::MaterialTechniqueSet* find_techset(const std::string& name)
	{
		return static_cast<const target::MaterialTechniqueSet*>(find_named(target::ASSET_TYPE_TECHNIQUE_SET, name));
	}

	const target::Material* find_material(const std::string& techset)
	{
		const auto material = find_material_of(techset);
		return material ? static_cast<const target::Material*>(material->header) : nullptr;
	}

	std::string find_pixel_shader(const std::string& name)
	{
		const auto* shader = static_cast<const target::MaterialPixelShader*>(find_named(target::ASSET_TYPE_PIXELSHADER, name));
		return shader ? std::string(reinterpret_cast<const char*>(shader->prog.loadDef.program), shader->prog.loadDef.programSize) : std::string{};
	}

	void dump_shaders(const target::MaterialTechniqueSet* techset)
	{
		for (const auto* technique : techset->techniques)
		{
			for (auto i = 0; technique && i < technique->hdr.passCount; i++)
			{
				const auto& pass = technique->passArray[i];
				dump_shader(target::ASSET_TYPE_VERTEXSHADER, pass.vertexShader, [](auto* shader) { target::vertex_shader::dump(shader); });
				dump_shader(target::ASSET_TYPE_HULLSHADER, pass.hullShader, [](auto* shader) { target::hull_shader::dump(shader); });
				dump_shader(target::ASSET_TYPE_DOMAINSHADER, pass.domainShader, [](auto* shader) { target::domain_shader::dump(shader); });
				dump_shader(target::ASSET_TYPE_PIXELSHADER, pass.pixelShader, [](auto* shader) { target::pixel_shader::dump(shader); });
			}
		}
	}

	void dump_material(target::Material* material, const std::string& techset)
	{
		const auto owner = find_material_of(techset);
		db_scope scope(*owner->zone->assets); // state bits index the tables of their zone
		target::material::dump(material);
	}

	void clear()
	{
		zones.clear();
		dumped_shaders.clear();
	}
}
