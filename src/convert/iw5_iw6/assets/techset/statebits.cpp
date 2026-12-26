#include <std_include.hpp>
#include "statebits.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		namespace
		{
			constexpr auto no_state = 0xFFu;
			constexpr auto opaque_blend = 0x012012u;
			constexpr auto opaque_alpha_blend = 0x012000u;

			const GfxStateBits* find_state(const Material* material, const std::uint32_t slot, const std::uint32_t pass)
			{
				const auto entry = material->stateBitsEntry[slot];
				if (entry == no_state || entry + pass >= material->stateBitsCount)
				{
					return nullptr;
				}

				return &material->stateBitsTable.get()[entry + pass];
			}

			blend_bits get_color_blend(const std::uint32_t bits)
			{
				return {bits & 0xF, bits >> 4 & 0xF, bits >> 8 & 0x7};
			}

			alpha_test get_alpha_test(const std::uint32_t bits)
			{
				return bits & zonetool::iw5::GFXS0_ATEST_DISABLE ? alpha_test::none : static_cast<alpha_test>(bits >> 12 & 0x3);
			}

			std::uint32_t convert_alpha_test(const alpha_test test)
			{
				switch (test)
				{
				case alpha_test::greater_0:
					return 2;
				case alpha_test::less_128:
					return 4;
				case alpha_test::greater_equal_128:
					return 6;
				default:
					return 1;
				}
			}

			std::uint32_t convert_blend(const std::uint32_t bits, const slot_group group, const region_class region)
			{
				if (group == slot_group::depth || group == slot_group::shadow)
				{
					return opaque_blend;
				}

				const auto color = get_color_blend(bits);
				const auto write_mask = (bits & zonetool::iw5::GFXS0_COLORWRITE_RGB ? 0x7u : 0u) | (bits & zonetool::iw5::GFXS0_COLORWRITE_ALPHA ? 0x8u : 0u);
				const auto lit_flag = group == slot_group::lit && region == region_class::opaque ? 0x10000000u : 0u;
				if (!color.operation || !write_mask)
				{
					return opaque_blend | write_mask << zonetool::iw6::GFXS_BLEND_COLORWRITE_SHIFT | lit_flag;
				}

				if (color.source == GFXS_BLEND_INVDESTALPHA && color.destination == GFXS_BLEND_ONE) // iw6 has no scene alpha
				{
					return opaque_alpha_blend | 0x122 | write_mask << zonetool::iw6::GFXS_BLEND_COLORWRITE_SHIFT | lit_flag;
				}

				auto alpha = opaque_alpha_blend;
				if (const auto alpha_bits = get_color_blend(bits >> 16); alpha_bits.operation)
				{
					alpha = alpha_bits.source << 12 | alpha_bits.destination << 16 | alpha_bits.operation << 20;
				}

				return color.source | color.destination << 4 | color.operation << 8 | alpha | write_mask << zonetool::iw6::GFXS_BLEND_COLORWRITE_SHIFT | lit_flag;
			}

			std::array<std::uint64_t, 11> create_depth_stencil_states(const std::uint32_t load_bits) // proven on 5058 stock states
			{
				const std::uint64_t depth = load_bits & ~0x30u;
				const auto flags = depth & 0xF;
				std::array<std::uint64_t, 11> states{};
				states[0] = 0x909ull << 32 | depth;
				states[1] = 0xE002ull << 32 | 0x40240240 | flags;
				states[2] = 0xE002ull << 32 | 0x40248240 | flags;
				states[3] = 0x404ull << 32 | depth;
				states[4] = 0x202ull << 32 | 0xE02E0241 | flags;
				states[5] = states[0] | 1;
				states[6] = states[1] | 1;
				states[7] = states[2] | 1;
				states[8] = 0xFFFFull << 32 | depth | 0xE03E0341;
				states[9] = states[8] & ~0xCull;
				states[10] = 0xFFFFull << 32 | depth;
				return states;
			}

			converted_state convert_state(const GfxStateBits& asset, const slot_group group, const region_class region)
			{
				converted_state state{};
				const auto [bits, depth_bits] = std::to_array(asset.loadBits);
				const auto writes_color = group != slot_group::depth && group != slot_group::shadow
					&& (bits & (zonetool::iw5::GFXS0_COLORWRITE_RGB | zonetool::iw5::GFXS0_COLORWRITE_ALPHA));
				const auto is_wireframe = (bits & zonetool::iw5::GFXS0_POLYMODE_LINE) != 0;
				const auto writes_gamma = writes_color && !is_wireframe && region != region_class::gamma;

				state.load_bits[0] = convert_alpha_test(get_alpha_test(bits)) | (bits >> 14 & 3) << 3 | (is_wireframe ? 0x20 : 0) | (writes_gamma ? 0x40 : 0);
				state.load_bits[1] = depth_bits;
				state.load_bits[2] = convert_blend(bits, group, region);
				state.depth_stencil = create_depth_stencil_states(depth_bits);
				state.blend = state.load_bits[2] >> zonetool::iw6::GFXS_BLEND_COLORWRITE_SHIFT & 0xF ? state.load_bits[2] & 0x0FFFFFFF : opaque_blend;
				state.rasterizer = static_cast<std::uint8_t>((state.load_bits[0] >> 3 & 3) | (depth_bits >> 4 & 3) << 2 | (state.load_bits[0] >> 5 & 1) << 4
					| ((state.load_bits[0] & 7) >> 1) << 5 | (state.load_bits[0] >> 6 & 1) << 7);
				return state;
			}

			slot_state get_slot_state(const Material* material, const std::uint32_t slot, const region_class region)
			{
				const auto state = find_state(material, slot, 0);
				if (!state)
				{
					return {};
				}

				const auto bits = static_cast<std::uint32_t>(state->loadBits[0]);
				const auto blend = get_color_blend(bits);
				slot_state result{};
				result.test = get_alpha_test(bits);
				result.is_gamma_space = region != region_class::gamma && !(bits & zonetool::iw5::GFXS0_GAMMAWRITE);
				result.is_double_multiply = result.is_gamma_space && blend.operation && blend.source == GFXS_BLEND_DESTCOLOR && blend.destination == GFXS_BLEND_SRCCOLOR;
				return result;
			}

			bool has_gamma_blend(const Material* material, const MaterialTechniqueSet* techset, const region_class region)
			{
				const auto slot = zonetool::iw5::TECHNIQUE_EMISSIVE;
				const auto technique = techset->techniques[slot].get();
				const auto state = find_state(material, slot, 0);
				if (!technique || !state || convert_camera_region(material) != zonetool::iw6::CAMERA_REGION_EMISSIVE)
				{
					return false;
				}

				const auto reads_scene = technique->flags & (zonetool::iw6::MTL_TECHFLAG_NEEDS_RESOLVED_POST_SUN | zonetool::iw6::MTL_TECHFLAG_NEEDS_RESOLVED_SCENE);
				const auto blend = get_color_blend(static_cast<std::uint32_t>(state->loadBits[0]));
				return !reads_scene && get_slot_state(material, slot, region).is_gamma_space
					&& blend.operation && blend.source == GFXS_BLEND_SRCALPHA && blend.destination == GFXS_BLEND_INVSRCALPHA;
			}

			bool has_fog_pass(const MaterialTechniqueSet* techset)
			{
				return std::ranges::any_of(techset->techniques, [](const auto& technique) { return technique && technique->passCount > 1; });
			}

			region_class get_region_class(const Material* material, const MaterialTechniqueSet* techset)
			{
				switch (convert_camera_region(material))
				{
				case zonetool::iw6::CAMERA_REGION_LIT_OPAQUE:
					return region_class::opaque;
				case zonetool::iw6::CAMERA_REGION_LIT_DECAL:
					return region_class::unfogged;
				case zonetool::iw6::CAMERA_REGION_NONE:
					return region_class::gamma;
				default:
					return has_fog_pass(techset) ? region_class::unfogged : region_class::fogged;
				}
			}

			std::uint32_t add_states(std::vector<converted_state>& table, const std::vector<converted_state>& states)
			{
				const auto existing = std::ranges::search(table, states, {}, &converted_state::load_bits, &converted_state::load_bits);
				if (!existing.empty())
				{
					return static_cast<std::uint32_t>(existing.begin() - table.begin());
				}

				const auto index = static_cast<std::uint32_t>(table.size());
				table.insert(table.end(), states.begin(), states.end());
				return index;
			}

			void dump_state_table(const std::string& techset, const std::string& name, const std::vector<converted_state>& table)
			{
				ordered_json data = json::array();
				for (const auto& state : table)
				{
					ordered_json entry;
					entry["loadBits"] = state.load_bits;
					entry["depthStencilStateBits"] = state.depth_stencil;
					entry["blendStateBits"] = std::array{state.blend};
					entry["rasterizerState"] = state.rasterizer;
					data.push_back(entry);
				}

				filesystem::file file("techsets\\state\\"s + techset + "\\"s + name + ".statebitsmap"s);
				file.open("wb");
				file.write(data.dump(4));
				file.close();
			}
		}

		std::uint8_t convert_camera_region(const Material* material)
		{
			const auto is_decal_sort = material->info.sortKey >= 6 && material->info.sortKey < 20;
			switch (material->cameraRegion)
			{
			case zonetool::iw5::CAMERA_REGION_LIT_OPAQUE:
				return is_decal_sort ? zonetool::iw6::CAMERA_REGION_LIT_DECAL : zonetool::iw6::CAMERA_REGION_LIT_OPAQUE;
			case zonetool::iw5::CAMERA_REGION_LIT_TRANS:
				return is_decal_sort ? zonetool::iw6::CAMERA_REGION_LIT_DECAL : zonetool::iw6::CAMERA_REGION_LIT_TRANS;
			case zonetool::iw5::CAMERA_REGION_EMISSIVE:
				return zonetool::iw6::CAMERA_REGION_EMISSIVE;
			case zonetool::iw5::CAMERA_REGION_DEPTH_HACK:
				return zonetool::iw6::CAMERA_REGION_DEPTH_HACK;
			case zonetool::iw5::CAMERA_REGION_NONE:
				return zonetool::iw6::CAMERA_REGION_NONE;
			default:
				throw std::runtime_error(utils::string::va("material %s has an unknown camera region %d", material->name.get(), material->cameraRegion));
			}
		}

		std::uint8_t convert_state_flags(const Material* material)
		{
			const auto is_iw3 = current_source_game() == source_game::iw3;
			return static_cast<std::uint8_t>(is_iw3 ? material->stateFlags : material->stateFlags & ~zonetool::iw6::STATE_FLAG_CULL_FRONT); // 0x2 is not cull front in iw4 and iw5
		}

		slot_group get_slot_group(const std::uint32_t slot)
		{
			if (slot >= zonetool::iw5::TECHNIQUE_LIT_BEGIN && slot < zonetool::iw5::TECHNIQUE_LIGHT_SPOT)
			{
				return slot_group::lit;
			}

			switch (slot)
			{
			case zonetool::iw5::TECHNIQUE_DEPTH_PREPASS:
				return slot_group::depth;
			case zonetool::iw5::TECHNIQUE_BUILD_SHADOWMAP_DEPTH:
				return slot_group::shadow;
			case zonetool::iw5::TECHNIQUE_UNLIT:
				return slot_group::unlit;
			case zonetool::iw5::TECHNIQUE_EMISSIVE:
			case zonetool::iw5::TECHNIQUE_EMISSIVE_DFOG:
			case zonetool::iw5::TECHNIQUE_EMISSIVE_SHADOW:
			case zonetool::iw5::TECHNIQUE_EMISSIVE_SHADOW_DFOG:
				return slot_group::emissive;
			case zonetool::iw5::TECHNIQUE_LIGHT_SPOT:
			case zonetool::iw5::TECHNIQUE_LIGHT_OMNI:
			case zonetool::iw5::TECHNIQUE_LIGHT_SPOT_SHADOW:
			case zonetool::iw5::TECHNIQUE_LIGHT_SPOT_SHADOW_CUCOLORIS:
				return slot_group::light;
			case zonetool::iw5::TECHNIQUE_THERMAL:
				return slot_group::thermal;
			default:
				return slot_group::debug;
			}
		}

		material_variant get_material_variant(const Material* material, const MaterialTechniqueSet* techset)
		{
			material_variant variant{};
			variant.region = get_region_class(material, techset);
			variant.is_gamma_blend = has_gamma_blend(material, techset, variant.region);

			std::set<slot_group> known;
			for (auto slot = 0u; slot < zonetool::iw5::TECHNIQUE_COUNT; slot++)
			{
				const auto group = get_slot_group(slot);
				if (group == slot_group::debug || !techset->techniques[slot] || !find_state(material, slot, 0))
				{
					continue;
				}

				if (known.emplace(group).second)
				{
					variant.groups[static_cast<std::size_t>(group)] = get_slot_state(material, slot, variant.region);
				}
			}

			return variant;
		}

		std::string get_variant_suffix(const material_variant& variant)
		{
			auto key = static_cast<std::uint32_t>(variant.is_gamma_blend) << 2 | static_cast<std::uint32_t>(variant.region);
			const auto add = [&](const std::uint32_t value, const std::uint32_t bits)
			{
				key = key << bits | value;
			};

			for (auto i = 0u; i < static_cast<std::uint32_t>(slot_group::debug); i++)
			{
				const auto group = static_cast<slot_group>(i);
				const auto& state = variant.groups[i];
				add(static_cast<std::uint32_t>(state.test), 2);
				if (group == slot_group::depth || group == slot_group::shadow)
				{
					continue;
				}

				add(state.is_gamma_space, 1);
				if (group != slot_group::light && group != slot_group::thermal)
				{
					add(state.is_double_multiply, 1);
				}
			}

			if (!key)
			{
				return {};
			}

			std::string digits;
			for (; key; key /= 36)
			{
				digits.insert(digits.begin(), "0123456789abcdefghijklmnopqrstuvwxyz"[key % 36]);
			}

			return "_at" + digits;
		}

		pixel_options get_pixel_options(const material_variant& variant, const slot_group group)
		{
			const auto& state = variant.groups[static_cast<std::size_t>(group)];
			pixel_options options{};
			options.test = state.test;
			options.writes_color = group != slot_group::depth && group != slot_group::shadow;
			options.is_gamma_space = state.is_gamma_space;
			options.is_double_multiply = state.is_double_multiply;
			options.is_gamma_blend = variant.is_gamma_blend && group == slot_group::emissive;
			options.is_opaque = variant.region == region_class::opaque && group != slot_group::light;
			options.drops_fog = variant.region == region_class::opaque || variant.region == region_class::unfogged;
			options.keeps_gamma = variant.region == region_class::gamma;
			return options;
		}

		void dump_states(const Material* material, const std::string& techset, const std::string& name, const material_variant& variant,
			const std::map<std::uint32_t, state_source>& slots)
		{
			std::array<std::uint8_t, zonetool::iw6::TECHNIQUE_COUNT> entries{};
			entries.fill(no_state);

			std::vector<converted_state> table;
			for (const auto& [target, source] : slots)
			{
				std::vector<converted_state> states;
				for (auto pass = 0u; pass < source.pass_count; pass++)
				{
					if (const auto state = find_state(material, source.slot, pass))
					{
						states.emplace_back(convert_state(*state, source.group, variant.region));
					}
				}

				if (states.size() != source.pass_count)
				{
					ZONETOOL_ERROR("material \"%s\" has no state bits for technique %u", material->name.get(), source.slot);
					continue;
				}

				entries[target] = static_cast<std::uint8_t>(add_states(table, states));
			}

			zonetool::iw6::techset::dump_statebits(techset, name, entries.data());
			dump_state_table(techset, name, table);
		}
	}
}
