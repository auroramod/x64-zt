#pragma once

#include <iw5/iw5.hpp>
#include <iw6/iw6.hpp>

#include <x86_stage.hpp>

#include "assets/common/stock_names.hpp"

namespace zonetool::iw5::converter::iw6
{
	enum class source_game
	{
		iw3,
		iw4,
		iw5,
	};

	source_game current_source_game();
	void set_source_game(source_game game);
	std::string get_game_suffix();
	std::string convert_mapents_ids(const std::string& source);

	template <typename T>
	T* native(const zonetool::x86::pointer<T>& pointer)
	{
		return pointer.get();
	}

	template <typename T>
	T* native(T* pointer)
	{
		return pointer;
	}

	template <typename A, typename B>
	std::size_t byte_distance(const A* from, const B* to)
	{
		return static_cast<std::size_t>(reinterpret_cast<const char*>(from) - reinterpret_cast<const char*>(to));
	}

	template <typename T>
	const char* get_target_name(const char* name, utils::memory::allocator& allocator)
	{
		if constexpr (std::is_same_v<T, zonetool::iw6::GfxImage>)
		{
			return stock_names::get_unique_name(zonetool::iw6::ASSET_TYPE_IMAGE, name, allocator);
		}
		else if constexpr (std::is_same_v<T, zonetool::iw6::Material>)
		{
			return stock_names::get_unique_name(zonetool::iw6::ASSET_TYPE_MATERIAL, name, allocator);
		}
		else if constexpr (std::is_same_v<T, zonetool::iw6::XModel>)
		{
			return stock_names::get_unique_name(zonetool::iw6::ASSET_TYPE_XMODEL, name, allocator);
		}
		else
		{
			return name;
		}
	}

	template <typename T, typename S>
	T* name_reference(S* source, utils::memory::allocator& allocator)
	{
		if (!source)
		{
			return nullptr;
		}

		const auto reference = allocator.allocate<T>();
		if constexpr (requires { source->aliasName; })
		{
			reference->aliasName = native(source->aliasName);
		}
		else
		{
			reference->name = get_target_name<T>(native(source->name), allocator);
		}
		return reference;
	}

	template <typename T, typename S>
	void assign_reference(T*& target, const zonetool::x86::pointer<S>& source, utils::memory::allocator& allocator)
	{
		if constexpr (std::is_same_v<std::remove_cv_t<T>, char>)
		{
			target = source.get();
		}
		else if constexpr (requires { source->name; } || requires { source->aliasName; })
		{
			target = name_reference<T>(source.get(), allocator);
		}
		else
		{
			static_assert(sizeof(T) == sizeof(S));
			target = reinterpret_cast<T*>(source.get());
		}
	}
}

#define REINTERPRET_CAST_SAFE_TO_FROM(__TO__, __FROM__) 	static_assert(sizeof(*__TO__) == sizeof(*zonetool::iw5::converter::iw6::native(__FROM__))); 	__TO__ = reinterpret_cast<decltype(__TO__)>(zonetool::iw5::converter::iw6::native(__FROM__));
