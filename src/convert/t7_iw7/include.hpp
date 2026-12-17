#pragma once

#include <t7/t7.hpp>
#include <iw7/iw7.hpp>

namespace zonetool::t7::converter::iw7
{
	const std::filesystem::path& iw7_folder();
	void set_iw7_folder(const std::filesystem::path& folder);
	const char* option(const std::string& name);

	template <typename T>
	T* find_asset(const XAssetType type, const char* name)
	{
		return name ? static_cast<T*>(db_find_asset(type, name)) : nullptr;
	}
}

#define COPY_VALUE(name) \
		static_assert(sizeof(new_asset->name) == sizeof(asset->name)); \
		new_asset->name = asset->name;

#define REINTERPRET_CAST_SAFE(name) \
		static_assert(sizeof(*new_asset->name) == sizeof(*asset->name)); \
		new_asset->name = reinterpret_cast<decltype(new_asset->name)>(asset->name);
