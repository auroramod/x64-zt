#include <std_include.hpp>

#include "../include.hpp"
#include "animpackage.hpp"

namespace zonetool::iw8::converter::iw9::animpackage
{
	namespace
	{
		namespace target = zonetool::iw9;

		constexpr index_range anim_ranges[] =
		{
			{ 29, 29, 49 }, { 31, 31, 59 }, { 46, 49, 98 }, { 50, 61, 106 }, { 63, 66, 131 }, { 68, 122, 140 },
			{ 164, 164, 278 }, { 169, 170, 285 }, { 236, 237, 531 }, { 238, 244, 539 }, { 262, 303, 564 },
			{ 304, 321, 618 }, { 322, 336, 648 }, { 337, 369, 671 }, { 371, 371, 706 }, { 375, 375, 722 },
			{ 400, 405, 1303 }, { 407, 407, 1311 }, { 412, 412, 1317 }, { 432, 434, 1378 }, { 468, 477, 1458 },
			{ 488, 495, 1522 }, { 508, 517, 1586 }, { 548, 555, 1714 }, { 568, 575, 1778 }, { 609, 613, 1907 },
		};

		constexpr index_range timer_ranges[] =
		{
			{ 0, 4, 0 }, { 5, 34, 6 }, { 35, 35, 40 }, { 36, 36, 42 }, { 38, 38, 39 }, { 39, 39, 41 }, { 40, 40, 43 },
			{ 41, 41, 47 }, { 46, 47, 37 }, { 48, 55, 81 }, { 66, 66, 89 }, { 67, 67, 90 }, { 68, 75, 93 },
			{ 76, 84, 101 }, { 85, 87, 115 }, { 91, 125, 126 }, { 126, 128, 173 }, { 129, 129, 183 }, { 130, 130, 182 },
			{ 131, 133, 195 }, { 134, 136, 199 }, { 137, 139, 203 }, { 144, 144, 185 }, { 145, 145, 184 },
			{ 146, 158, 207 }, { 159, 169, 278 }, { 171, 175, 221 }, { 180, 180, 309 },
		};

		constexpr timer_value timer_defaults[] = // stock mode
		{
			{ 5, 1500 }, { 36, 100 }, { 41, 65535 }, { 44, 65535 }, { 46, 65535 }, { 49, 2000 }, { 50, 2000 },
			{ 51, 65535 }, { 54, 65535 }, { 59, 65535 }, { 62, 65535 }, { 71, 65535 }, { 90, 65535 }, { 91, 500 },
			{ 92, 500 }, { 99, 600 }, { 100, 200 }, { 113, 391 }, { 114, 400 }, { 118, 500 }, { 119, 4000 },
			{ 120, 433 }, { 121, 600 }, { 122, 200 }, { 123, 750 }, { 124, 750 }, { 125, 4800 }, { 161, 800 },
			{ 162, 2700 }, { 163, 2200 }, { 164, 2230 }, { 165, 2000 }, { 166, 800 }, { 167, 800 }, { 168, 800 },
			{ 169, 800 }, { 170, 800 }, { 171, 800 }, { 172, 800 }, { 174, 200 }, { 175, 200 }, { 176, 733 },
			{ 177, 1200 }, { 178, 400 }, { 179, 1000 }, { 180, 4600 }, { 181, 400 }, { 182, 65535 }, { 183, 65535 },
			{ 184, 65535 }, { 185, 65535 }, { 188, 65535 }, { 191, 65535 }, { 194, 65535 }, { 279, 65535 }, { 281, 1200 },
			{ 283, 200 }, { 285, 200 }, { 290, 200 }, { 291, 200 }, { 297, 210 }, { 298, 310 }, { 299, 160 }, { 300, 260 },
			{ 301, 160 }, { 302, 160 }, { 303, 350 }, { 304, 10 }, { 305, 1000 }, { 306, 10 }, { 307, 10 }, { 308, 100 },
			{ 309, 65535 }, { 310, 65535 }, { 311, 65535 }, { 312, 65535 },
		};

		int target_index(const index_range* ranges, const std::size_t count, const unsigned int index)
		{
			for (auto i = 0u; i < count; i++)
			{
				if (index >= ranges[i].first && index <= ranges[i].last)
				{
					return ranges[i].target_first + index - ranges[i].first;
				}
			}

			return -1;
		}

		target::XAnimParts* anim_reference(const XAnimParts* anim, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::XAnimParts>();
			result->name = target::xhash_named(anim->name);
			return result;
		}

		target::XAnimParts** convert_anims(const WeaponAnimPackage* asset, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate_array<target::XAnimParts*>(0x779);
			if (!asset->anims)
			{
				return result;
			}

			auto dropped = 0u;
			for (auto i = 0u; i < NUM_WEAP_ANIMS; i++)
			{
				const auto anim = asset->anims[i];
				if (!anim)
				{
					continue;
				}

				const auto index = target_index(anim_ranges, std::size(anim_ranges), i);
				if (index < 0)
				{
					ZONETOOL_WARNING("animpkg \"%s\": anim %u \"%s\" has no IW9 slot", asset->name, i, anim->name);
					dropped++;
					continue;
				}

				result[index] = anim_reference(anim, allocator);
			}

			if (result[1379] && !result[1380])
			{
				result[1380] = result[1379];
			}

			if (dropped)
			{
				ZONETOOL_WARNING("animpkg \"%s\": dropped %u anims", asset->name, dropped);
			}

			return result;
		}

		target::WeaponAnimPackageTimers* convert_timers(const WeaponAnimPackage* asset, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::WeaponAnimPackageTimers>();
			auto* const values = result->values;
			for (const auto& entry : timer_defaults)
			{
				values[entry.index] = entry.value;
			}

			const auto timers = asset->timers;
			if (timers)
			{
				const auto source = reinterpret_cast<const unsigned short*>(timers);
				for (auto i = 0u; i < sizeof(WeaponAnimPackageStateTimers) / sizeof(unsigned short); i++)
				{
					const auto index = target_index(timer_ranges, std::size(timer_ranges), i);
					if (index >= 0)
					{
						if (source[i] != 0xFFFF || values[index] == 0xFFFF || values[index] == 0)
						{
							values[index] = source[i];
						}
					}
				}

				if (timers->iRechamberTime)
				{
					values[5] = timers->iRechamberTime;
				}
			}

			if (asset->anims && asset->anims[433])
			{
				unsigned short inspect_ms = (timers && timers->inspectTime && timers->inspectTime != 0xFFFF) ? timers->inspectTime : 0;
				if (inspect_ms == 0)
				{
					const auto* anim = asset->anims[433];
					if (anim->numframes == 0 || anim->framerate <= 0.0f)
					{
						if (const auto* loaded = static_cast<const XAnimParts*>(db_find_asset(ASSET_TYPE_XANIMPARTS, anim->name)))
						{
							anim = loaded;
						}
					}
					if (anim->numframes > 0 && anim->framerate > 0.0f)
					{
						inspect_ms = static_cast<unsigned short>(std::lround(anim->numframes * 1000.0f / anim->framerate));
					}
				}
				if (inspect_ms > 0)
				{
					values[309] = inspect_ms;
					values[310] = inspect_ms > 800 ? static_cast<unsigned short>(inspect_ms - 800) : inspect_ms;
					values[311] = values[309];
					values[312] = values[310];
				}
			}

			return result;
		}

		target::AnimTime* convert_footstep_times(const FootstepTime* steps, const unsigned short count, utils::memory::allocator& allocator)
		{
			if (!count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::AnimTime>(count);
			for (auto i = 0u; i < count; i++)
			{
				result[i].time = steps[i].time;
				result[i].unknown4 = steps[i].isLeft;
			}

			return result;
		}

		target::AnimTime* convert_movement_times(const MovementTime* movements, const unsigned short count, utils::memory::allocator& allocator)
		{
			if (!count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::AnimTime>(count);
			for (auto i = 0u; i < count; i++)
			{
				result[i].time = movements[i].time;
				result[i].unknown4 = movements[i].isLeadIn;
			}

			return result;
		}

		template <typename T>
		unsigned short count_times(const T* times)
		{
			auto count = 0u;
			while (count < 32 && times[count].time != std::numeric_limits<float>::lowest())
			{
				count++;
			}

			return static_cast<unsigned short>(count);
		}

		target::AnimTimePair* convert_footsteps(const FootstepAnim* footstep, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate_array<target::AnimTimePair>(13);
			if (!footstep)
			{
				return result;
			}

			for (auto i = 0; i < 13; i++)
			{
				const auto& source = footstep[i];
				auto& entry = result[i];
				entry.leftCount = source.leftCount;
				entry.numTimes1 = count_times(source.step);
				entry.numTimes2 = count_times(source.movement);
				entry.times1 = convert_footstep_times(source.step, entry.numTimes1, allocator);
				entry.times2 = convert_movement_times(source.movement, entry.numTimes2, allocator);
			}

			return result;
		}

		target::BlendSpace2DDef** convert_blend_spaces(BlendSpace2DDef* const* blend_spaces, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate_array<target::BlendSpace2DDef*>(8);
			if (!blend_spaces)
			{
				return result;
			}

			for (auto i = 0; i < 8; i++)
			{
				if (const auto blend_space = blend_spaces[i])
				{
					result[i] = allocator.allocate<target::BlendSpace2DDef>();
					result[i]->name = target::xhash_named(blend_space->name);
				}
			}

			return result;
		}

		void convert_time_sets(target::WeaponAnimPackage* result, utils::memory::allocator& allocator)
		{
			for (auto& time_set : result->timeSets)
			{
				for (auto& entry : time_set.unknown0)
				{
					entry[0] = 0xFFFF;
					entry[1] = 0xFFFF;
					entry[2] = 0xFFFF;
				}

				time_set.sets = allocator.allocate_array<target::AnimTimeCounted>(8);
			}
		}
	}

	target::WeaponAnimPackage* convert(const WeaponAnimPackage* asset, utils::memory::allocator& allocator)
	{
		const auto result = allocator.allocate<target::WeaponAnimPackage>();
		result->name = target::xhash_named(asset->name);
		result->anims = convert_anims(asset, allocator);
		result->timers = convert_timers(asset, allocator);
		result->meleeAnimPrimaryType = asset->meleeAnimPrimaryType;
		result->meleeAnimPrimaryCount = asset->meleeAnimPrimaryCount;
		result->meleeAnimPrimarySet = asset->meleeAnimPrimarySet;
		result->meleeRandomizeAnims = asset->meleeRandomizeAnims;
		result->meleeAnimAltType = asset->meleeAnimAltType;
		result->meleeAnimAltCount = asset->meleeAnimAltCount;
		result->meleeAnimAltSet = asset->meleeAnimAltSet;
		result->altMeleeRandomizeAnims = asset->altMeleeRandomizeAnims;
		result->blendSpaces = convert_blend_spaces(asset->blendSpaces, allocator);
		result->footsteps = convert_footsteps(asset->footstep, allocator);
		result->unknown70 = allocator.allocate_array<target::AnimTimeList>(11);
		result->unknown78 = allocator.allocate_array<target::AnimTimeList>(11);
		result->unknown80 = allocator.allocate_array<target::AnimTimePair>(11);
		convert_time_sets(result, allocator);
		return result;
	}

	target::WeaponAnimPackage* reference(const WeaponAnimPackage* asset, utils::memory::allocator& allocator)
	{
		if (!asset)
		{
			return nullptr;
		}

		const auto result = allocator.allocate<target::WeaponAnimPackage>();
		result->name = target::xhash_named(asset->name);
		return result;
	}

	void dump(const WeaponAnimPackage* asset)
	{
		utils::memory::allocator allocator;
		target::weapon_anim_package::dump(convert(asset, allocator));
		add_csv_row("animpkg", asset->name);
	}
}
