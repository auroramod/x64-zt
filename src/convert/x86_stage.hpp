#pragma once

#define COPY_VALUE(__name__) \
	static_assert(sizeof(new_asset->__name__) == sizeof(asset->__name__)); \
	new_asset->__name__ = asset->__name__;

#define COPY_ARR(__name__) \
	static_assert(sizeof(new_asset->__name__) == sizeof(asset->__name__)); \
	std::memcpy(&new_asset->__name__, &asset->__name__, sizeof(new_asset->__name__));

#define COPY_POINTER(__name__) \
	static_assert(sizeof(*asset->__name__.get()) == sizeof(*new_asset->__name__.get())); \
	new_asset->__name__.value = asset->__name__.value;

#define COPY_POINTER_RAW(__name__) \
	new_asset->__name__.value = asset->__name__.value;

template <typename T>
void remap_shadow_techset(T* techset, zonetool::x86::pointer<T> T::* remapped, const std::int32_t type)
{
	if (!techset)
	{
		return;
	}

	std::string name = techset->name.get();
	techset->*remapped = nullptr;

	const auto offset = name.find("_sm_");
	if (offset == std::string::npos)
	{
		return;
	}

	name.replace(offset, std::strlen("_sm_"), "_hsm_"); // hardware shadow map compare
	const auto twin = static_cast<T*>(zonetool::db_find_asset(type, name));
	if (!twin)
	{
		ZONETOOL_WARNING("techset \"%s\" has no hardware shadow map variant", techset->name.get());
		return;
	}

	twin->*remapped = nullptr;
	techset->*remapped = twin;
}

template <typename World>
bool is_sun_sprite(const void* material, const std::int32_t world_type)
{
	auto result = false;
	zonetool::db_enum_assets(world_type, [&](void* header)
	{
		result |= static_cast<World*>(header)->sun.spriteMaterial.get() == material;
	});

	return result;
}
