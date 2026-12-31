#pragma once

#include <jup/jup.hpp>
#include <t10/t10.hpp>
#include <t10/zone/loader.hpp>

#include <game.hpp>

namespace zonetool::t10
{
	const game& definition();
}

namespace zonetool::jup::converter::t10
{
	void add_csv_row(std::string_view type, std::string_view name);
	bool has_csv_row(std::string_view type, std::string_view name);
	void add_server_asset(std::string_view type, std::string_view name);
	void add_server_ttlos(std::string_view name);
	void add_loading_asset(std::string_view type, std::string_view name);

	template <typename T>
	T* name_reference(const std::uint64_t name, utils::memory::allocator& allocator)
	{
		auto* reference = allocator.allocate<T>();
		reference->name.value = name;
		return reference;
	}

	inline std::uint64_t bare_hash(const std::uint64_t hash)
	{
		return hash & 0x7FFFFFFFFFFFFFFFull;
	}

	const std::filesystem::path& t10_folder();

	inline const std::array<std::string, 9> jup_common_zones = {
		"code_post_gfx",
		"global_stream_mp",
		"ingame_base_mp",
		"global_shared_mp",
		"global",
		"ingame_shared_mp",
		"ingame_mp",
		"global_base_mp",
		"ingame",
	};

	void visit_common_assets(XAssetType type, const std::function<bool()>& is_done, const std::function<void(void*)>& visit);

	struct t10_zone
	{
		std::shared_ptr<database> db;
		std::unique_ptr<zonetool::t10::loaded_zone> zone;
	};

	bool has_t10_zone(const std::string& name);
	t10_zone load_t10_zone(const std::string& name, const zonetool::t10::load_stop& stop = {});
}
