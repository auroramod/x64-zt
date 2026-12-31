#include <std_include.hpp>

#include "material.hpp"
#include "native_material.hpp"
#include "streamed_data.hpp"

#include <future>

#include <formats/shaders/dxil.hpp>
#include <formats/shaders/dxil_rebind.hpp>
#include <t10/xpak.hpp>
#include <utils/flags.hpp>

namespace zonetool::t10::converter::sat::native_shaders
{
	namespace
	{
		constexpr auto donor_limit = 256;

		std::unique_ptr<donor_library> library;
		std::unordered_map<std::string, std::optional<native_techset>> native_techsets;
		std::string dumped_rows;
		std::string dumped_region_rows;

		std::uint64_t bare_hash(const std::uint64_t name)
		{
			return name & 0x7FFFFFFFFFFFFFFF;
		}

		template <typename T>
		T* copy_array(const T* data, const std::size_t count, utils::memory::allocator& allocator)
		{
			auto* result = allocator.allocate_array<T>(count);
			std::memcpy(result, data, count * sizeof(T));
			return result;
		}

		bool is_source_lit_slot(const std::uint32_t slot)
		{
			switch (slot)
			{
			case TECHNIQUE_SLOT_LIT:
			case TECHNIQUE_SLOT_LIT_1:
			case TECHNIQUE_SLOT_LIT_2:
			case TECHNIQUE_SLOT_LIT_3:
			case TECHNIQUE_SLOT_LIT_4:
			case TECHNIQUE_SLOT_LIT_5:
				return true;
			default:
				return false;
			}
		}

		std::size_t get_source_view(const std::uint32_t slot)
		{
			return slot / (TECHNIQUE_SLOT_LIT_2 - TECHNIQUE_SLOT_LIT);
		}

		std::size_t get_target_view(const std::uint32_t slot)
		{
			return slot / (target::TECHNIQUE_SLOT_LIT_1 - target::TECHNIQUE_SLOT_LIT);
		}

		bool is_target_lit_slot(const std::uint32_t slot)
		{
			return slot == target::TECHNIQUE_SLOT_LIT || slot == target::TECHNIQUE_SLOT_LIT_1 || slot == target::TECHNIQUE_SLOT_LIT_2;
		}

		void load_library()
		{
			library = std::make_unique<donor_library>();
			dxil::load_compiler(sat_folder());
			const auto techset_zones = techset_catalog::get_map_techsets();
			for (const auto& name : techset_zones | std::views::values | std::ranges::to<std::set>())
			{
				auto& zone = library->zones.emplace_back(db_create());
				db_scope scope(*zone.db);
				zone.data = target::load_zone(techset_catalog::get_target_path(name));
				for (const auto& asset : zone.data->assets)
				{
					if (asset.referenced || asset.type != target::ASSET_TYPE_TECHNIQUE_SET)
					{
						continue;
					}

					const auto* techset = static_cast<const target::MaterialTechniqueSet*>(asset.header);
					const auto hash = bare_hash(techset->name.value);
					if (const auto layout = techset_catalog::find_layout(hash))
					{
						library->techsets.try_emplace(hash, donor_techset{.owner = zone.db.get(), .techset = techset, .masks = *layout});
					}
				}
			}
		}

		std::string read_container(const std::string& data)
		{
			const auto container = dxil::find_container(data);
			if (!container)
			{
				throw std::runtime_error("a shader has no program");
			}

			return std::string(*container);
		}

		std::string read_target_shader(const target::MaterialShader& shader)
		{
			const auto& load_def = shader.loadDef;
			return read_container(load_def.flags & target::SHADER_LOAD_DEF_RESIDENT ? std::string(load_def.program, load_def.programSize)
				: streamed_data::read_target(target::load_def_stream_key(load_def)).value_or(""));
		}

		std::string read_source_shader(const MaterialShader& shader)
		{
			const auto& load_def = shader.loadDef;
			return read_container(load_def.flags & SHADER_LOAD_DEF_RESIDENT ? std::string(load_def.program, load_def.programSize)
				: xpak::read(load_def_stream_key(load_def)).value_or(""));
		}

		void add_slots(buffer_slots& slots, const buffer_slots& added)
		{
			slots.constants.insert(added.constants.begin(), added.constants.end());
			slots.textures.insert(added.textures.begin(), added.textures.end());
			slots.layer_constants.insert(added.layer_constants.begin(), added.layer_constants.end());
			slots.layer_textures.insert(added.layer_textures.begin(), added.layer_textures.end());
		}

		void load_donor(donor_techset& donor)
		{
			donor.layout = make_target_layout(donor.masks.masks, donor.masks.layer_count);
			std::map<std::uint64_t, const target::MaterialShader*> kept;
			std::set<std::uint64_t> replaced;
			for (std::size_t i = 0; i < target::get_technique_count(donor.techset); i++)
			{
				const auto* technique = donor.techset->maskedTechniques[i];
				if (!technique)
				{
					continue;
				}

				const auto lit = is_target_lit_slot(target::get_technique_type(donor.techset, i).value());
				for (auto stage = 0u; stage < std::size(technique->shaders); stage++)
				{
					const auto* shader = technique->shaders[stage];
					if (!shader || !shader->bytecodeSize)
					{
						continue;
					}

					if (lit && stage == target::MATERIAL_SHADER_PIXEL)
					{
						const auto& entry = donor.lighting.emplace(i, read_lighting_shader(read_target_shader(*shader), donor.layout)).first->second;
						add_slots(donor.reserved, entry.slots);
						replaced.emplace(shader->name.value);
					}
					else
					{
						kept.emplace(shader->name.value, shader);
					}
				}
			}

			if (donor.lighting.empty())
			{
				throw std::runtime_error("the donor has no lighting shader");
			}

			shared_resources shared;
			for (const auto& lighting : donor.lighting | std::views::values)
			{
				shared.merge(read_shared_resources(lighting));
			}

			for (auto& lighting : donor.lighting | std::views::values)
			{
				lighting.shared = shared;
			}

			for (const auto& [name, shader] : kept)
			{
				if (!replaced.contains(name))
				{
					add_slots(donor.reserved, read_buffer_slots(read_target_shader(*shader), donor.layout));
				}
			}
		}

		bool has_source_alpha_blend(const MaterialTechniqueSet& techset)
		{
			if (techset_catalog::is_blended(techset))
			{
				return true;
			}

			for (std::size_t i = 0; techset.maskedTechniques && i < get_technique_count(&techset); i++)
			{
				const auto* technique = techset.maskedTechniques[i];
				if (technique && is_source_lit_slot(get_technique_type(&techset, i).value())
					&& static_cast<unsigned int>(technique->stateBits.blendBits) != 0)
				{
					return true;
				}
			}

			return false;
		}

		std::uint64_t get_target_rt_blend_desc(const target::GfxStateBits& state, const unsigned int rt)
		{
			const auto selector = rt < 6
				? (state.blendBits[0] >> (52 + rt * 2)) & 3
				: (state.blendBits[1] >> (52 + (rt - 6) * 2)) & 3;
			switch (selector)
			{
			case 0: return state.blendBits[0] & target::GFX_BLEND_DESC_MASK;
			case 1: return (state.blendBits[0] >> 26) & target::GFX_BLEND_DESC_MASK;
			case 2: return state.blendBits[1] & target::GFX_BLEND_DESC_MASK;
			default: return (state.blendBits[1] >> 26) & target::GFX_BLEND_DESC_MASK;
			}
		}

		bool has_target_color_write(const target::MaterialTechnique& technique)
		{
			if (technique.renderTargetFormatCount == 0)
			{
				return false;
			}

			const auto independent = (technique.stateBits.blendBits[1] & target::GFX_BLEND_INDEPENDENT_ENABLE) != 0;
			const auto count = independent ? std::min<unsigned int>(technique.renderTargetFormatCount, 8u) : 1u;
			for (auto rt = 0u; rt < count; rt++)
			{
				const auto desc = get_target_rt_blend_desc(technique.stateBits, rt);
				if (((desc >> target::GFX_BLEND_WRITE_DISABLES_SHIFT) & target::GFX_BLEND_WRITE_DISABLES_MASK) != target::GFX_BLEND_WRITE_DISABLES_MASK)
				{
					return true;
				}
			}

			return false;
		}

		bool has_target_alpha_blend(const target::MaterialTechniqueSet& techset)
		{
			if (techset_catalog::is_blended(techset))
			{
				return true;
			}

			for (std::size_t i = 0; techset.maskedTechniques && i < target::get_technique_count(&techset); i++)
			{
				const auto* technique = techset.maskedTechniques[i];
				if (technique && is_target_lit_slot(target::get_technique_type(&techset, i).value())
					&& (get_target_rt_blend_desc(technique->stateBits, 0) & target::GFX_BLEND_ENABLE_MASK) != 0)
				{
					return true;
				}
			}

			return false;
		}

		bool is_source_two_sided(const MaterialTechniqueSet& techset)
		{
			auto found_lit = false;
			for (std::size_t i = 0; techset.maskedTechniques && i < get_technique_count(&techset); i++)
			{
				const auto* technique = techset.maskedTechniques[i];
				if (!technique || !is_source_lit_slot(get_technique_type(&techset, i).value()))
				{
					continue;
				}

				found_lit = true;
				if ((technique->stateBits.depthStencilRasterizerBits & GFX_RASTERIZER_CULL_MASK) == GFX_RASTERIZER_CULL_NONE)
				{
					return true;
				}
			}

			return !found_lit && techset.maskedTechniques && get_technique_count(&techset) && techset.maskedTechniques[0]
				&& (techset.maskedTechniques[0]->stateBits.depthStencilRasterizerBits & GFX_RASTERIZER_CULL_MASK) == GFX_RASTERIZER_CULL_NONE;
		}

		bool has_source_decal_offset(const MaterialTechniqueSet& techset)
		{
			for (std::size_t i = 0; techset.maskedTechniques && i < get_technique_count(&techset); i++)
			{
				const auto* technique = techset.maskedTechniques[i];
				if (technique && (technique->stateBits.depthStencilRasterizerBits & GFX_RASTERIZER_OFFSET_MASK) == GFX_RASTERIZER_OFFSET_DECAL)
				{
					return true;
				}
			}

			return false;
		}

		bool is_same_class(const MaterialTechniqueSet& source, const target::Material& converted, const target::MaterialTechniqueSet& donor)
		{
			constexpr auto target_flags = target::TECHSET_FLAG_UNKNOWN43 | target::TECHSET_FLAG_UNKNOWN47;
			return (donor.unknown8 & ~static_cast<std::uint64_t>(target_flags)) == source.unknown8
				&& donor.unknown10 == static_cast<std::uint64_t>(converted.unknown18) && donor.vertexType == source.vertexType
				&& techset_catalog::is_blended(donor) == techset_catalog::is_blended(source)
				&& has_target_alpha_blend(donor) == has_source_alpha_blend(source);
		}

		techset_catalog::techset_layout get_layout(const target::Material& converted)
		{
			techset_catalog::techset_layout result{.layer_count = converted.layerCount};
			copy_field(result.masks, *converted.bufferLayout);
			return result;
		}

		std::vector<donor_techset*> find_donors(const MaterialTechniqueSet& source, const target::Material& converted)
		{
			const auto layout = get_layout(converted);
			std::vector<std::pair<int, donor_techset*>> donors;
			for (auto& donor : library->techsets | std::views::values)
			{
				if (is_same_class(source, converted, *donor.techset))
				{
					donors.emplace_back(techset_catalog::get_layout_distance(layout, donor.masks), &donor);
				}
			}

			std::ranges::sort(donors, [](const auto& a, const auto& b)
			{
				return std::pair(a.first, a.second->techset->name.value) < std::pair(b.first, b.second->techset->name.value);
			});
			return donors | std::views::values | std::ranges::to<std::vector>();
		}

		bool is_loaded(donor_techset& donor, std::set<std::string>& errors)
		{
			if (!std::exchange(donor.loaded, true))
			{
				try
				{
					db_scope scope(*donor.owner);
					load_donor(donor);
				}
				catch (const std::exception& error)
				{
					donor.error = error.what();
				}
			}

			if (!donor.error.empty())
			{
				errors.emplace(donor.error);
			}

			return donor.error.empty();
		}

		std::uint32_t get_program_hash(const std::string& program)
		{
			auto hash = 0x811C9DC5u;
			for (const auto byte : program)
			{
				hash = (hash ^ static_cast<unsigned char>(byte)) * 0x01000193u;
			}

			return hash;
		}

		void set_pixel_shader(target::MaterialTechnique& technique, const std::string& name, const std::string& container, utils::memory::allocator& allocator)
		{
			GfxShaderProgramHeader header{};
			header.program = static_cast<std::uint64_t>(-4);
			header.programSize = static_cast<unsigned int>(container.size());
			const auto size = sizeof(header) + container.size();
			auto* program = allocator.allocate_array<char>(size);
			std::memcpy(program, &header, sizeof(header));
			std::memcpy(program + sizeof(header), container.data(), container.size());

			auto*& shader = technique.shaders[target::MATERIAL_SHADER_PIXEL];
			shader = copy_array(shader, 1, allocator);
			shader->name.value = bare_hash(target::xhash(name).value);
			shader->bytecodeSize = header.programSize;
			shader->programHash = get_program_hash(container);
			shader->loadDef.program = program;
			shader->loadDef.programSize = static_cast<unsigned int>(size);
			shader->loadDef.flags = target::SHADER_LOAD_DEF_RESIDENT;
		}

		void dump_techset(const donor_techset& donor, const std::string& name, const shader_programs& programs, const bool two_sided, const bool decal)
		{
			utils::memory::allocator allocator;
			const auto count = target::get_technique_count(donor.techset);
			auto* techset = copy_array(donor.techset, 1, allocator);
			techset->name.value = bare_hash(target::xhash(name).value);
			techset->maskedTechniques = copy_array(donor.techset->maskedTechniques, count, allocator);
			for (std::size_t i = 0; i < count; i++)
			{
				auto*& technique = techset->maskedTechniques[i];
				if (!technique)
				{
					continue;
				}

				const auto* shader = technique->shaders[target::MATERIAL_SHADER_PIXEL];
				const auto program = shader ? programs.find(shader->name.value) : programs.end();
				const auto spliced = program != programs.end();
				const auto clear_cull = two_sided && (technique->stateBits.depthStencilRasterizerBits & target::GFX_RASTERIZER_CULL_MASK) != target::GFX_RASTERIZER_CULL_NONE;
				const auto apply_decal = decal
					&& (technique->stateBits.depthStencilRasterizerBits & target::GFX_RASTERIZER_OFFSET_MASK) != target::GFX_RASTERIZER_OFFSET_SHADOW
					&& has_target_color_write(*technique);
				if (!spliced && !clear_cull && !apply_decal)
				{
					continue;
				}

				technique = copy_array(technique, 1, allocator);
				technique->name.value = bare_hash(target::xhash(std::format("{}_t{}", name, i)).value);
				if (spliced)
				{
					set_pixel_shader(*technique, std::format("{}_ps_{:016x}", name, program->first), program->second, allocator);
				}

				if (two_sided)
				{
					technique->stateBits.depthStencilRasterizerBits &= ~static_cast<std::uint64_t>(target::GFX_RASTERIZER_CULL_MASK);
				}

				if (apply_decal)
				{
					technique->stateBits.depthStencilRasterizerBits =
						(technique->stateBits.depthStencilRasterizerBits & ~static_cast<std::uint64_t>(target::GFX_RASTERIZER_OFFSET_MASK))
						| target::GFX_RASTERIZER_OFFSET_DECAL;
				}

				const auto states = static_cast<std::size_t>(technique->renderTargetFormatCount);
				technique->pipelineStates = states ? allocator.allocate_array<target::Packed128>(states) : nullptr;
				for (std::size_t state = 0; state < states; state++)
				{
					technique->pipelineStates[state].p0 = bare_hash(target::xhash(std::format("{}_pso_{}_{}", name, i, state)).value);
				}
			}

			db_scope scope(*donor.owner);
			target::technique_set::dump(techset);
			auto& rows = techset_catalog::dump_unmounted_shaders(*techset) ? dumped_region_rows : dumped_rows;
			rows += std::format("techset,{}\n", target::get_asset_name(target::ASSET_TYPE_TECHNIQUE_SET, techset));
		}

		std::vector<lit_shader> find_lit_shaders(const MaterialTechniqueSet& techset)
		{
			std::vector<lit_shader> shaders;
			for (std::size_t i = 0; i < get_technique_count(&techset); i++)
			{
				const auto* technique = techset.maskedTechniques[i];
				const auto* shader = technique ? technique->shaders[MATERIAL_SHADER_PIXEL] : nullptr;
				const auto slot = get_technique_type(&techset, i).value();
				if (shader && shader->bytecodeSize && is_source_lit_slot(slot))
				{
					shaders.emplace_back(get_source_view(slot), shader);
				}
			}

			return shaders;
		}

		source_material read_source_material(const MaterialTechniqueSet& techset, const buffer_layout& layout, std::set<std::string>& errors)
		{
			source_material result{};
			for (const auto& [view, shader] : find_lit_shaders(techset))
			{
				if (result.views[view].function)
				{
					continue;
				}

				try
				{
					result.views[view] = read_material_shader(read_source_shader(*shader), layout, techset_catalog::is_blended(techset));
					const auto& slots = result.views[view].slots;
					add_slots(result.slots, slots);
					result.slots.layer_constants.insert(slots.layer_constants.begin(), slots.layer_constants.end());
					result.slots.layer_textures.insert(slots.layer_textures.begin(), slots.layer_textures.end());
				}
				catch (const std::exception& error)
				{
					errors.emplace(error.what());
				}
			}

			return result;
		}

		bool route_slots(const slot_set& source, const slot_set& layered, const slot_set& reserved, const layer_slots& slots, const buffer_layout& layout, slot_map& route, slot_map& layer_route)
		{
			auto used = reserved;
			const auto has_slot = [&](const unsigned int slot)
			{
				return std::ranges::any_of(layout.entries, [&](const buffer_entry& entry) { return entry.texture == slots.texture && entry.slot == slot; });
			};

			const auto find_same = [&](const unsigned char slot) -> std::optional<unsigned char>
			{
				const auto converted = slots.texture ? material::convert_texture_slot(slot) : material::convert_constant_slot(slot);
				return converted && has_slot(*converted) && (slots.texture || material::is_same_constant(slot)) ? converted : std::nullopt;
			};

			for (const auto slot : source)
			{
				if (const auto same = find_same(slot))
				{
					used.emplace(*same);
				}
			}

			for (const auto slot : layered)
			{
				auto result = find_same(slot);
				for (auto candidate = slots.first; !result && candidate < slots.first + slots.stride; candidate++)
				{
					const auto layers = std::views::iota(0u, layout.layer_count);
					if (std::ranges::all_of(layers, [&](const unsigned int layer)
					{
						const auto copy = static_cast<unsigned char>(candidate + layer * slots.stride);
						return has_slot(copy) && !used.contains(copy);
					}))
					{
						result = static_cast<unsigned char>(candidate);
						std::ranges::for_each(layers, [&](const unsigned int layer) { used.emplace(static_cast<unsigned char>(candidate + layer * slots.stride)); });
					}
				}

				if (!result)
				{
					return false;
				}

				layer_route.emplace(slot, *result);
			}

			for (const auto slot : source)
			{
				const auto layer = slot >= slots.source_first ? (slot - slots.source_first) / slots.source_stride : 0;
				const auto first_layer_slot = static_cast<unsigned char>(slot - layer * slots.source_stride);
				if (const auto entry = layer_route.find(first_layer_slot); slot >= slots.source_first && entry != layer_route.end())
				{
					route.emplace(slot, static_cast<unsigned char>(entry->second + layer * slots.stride));
					continue;
				}

				auto result = find_same(slot);
				if (!result)
				{
					const auto entry = std::ranges::find_if(layout.entries, [&](const buffer_entry& candidate) { return candidate.texture == slots.texture && !used.contains(candidate.slot); });
					if (entry == layout.entries.end())
					{
						return false;
					}

					result = entry->slot;
					used.emplace(entry->slot);
				}

				route.emplace(slot, *result);
			}

			return true;
		}

		bool keeps_offsets(const donor_techset& donor, const buffer_layout& layout)
		{
			const auto has_layer_loads = donor.reserved.layer_constants.size() || donor.reserved.layer_textures.size();
			return (!has_layer_loads || layout.stride == donor.layout.stride) && std::ranges::all_of(donor.layout.entries, [&](const buffer_entry& entry)
			{
				return !(entry.texture ? donor.reserved.textures : donor.reserved.constants).contains(entry.slot)
					|| std::ranges::contains(layout.entries, std::tuple(entry.offset, entry.slot, entry.texture),
						[](const buffer_entry& other) { return std::tuple(other.offset, other.slot, other.texture); });
			});
		}

		bool add_layer_slot(const donor_techset& donor, const layer_slots& slots, const unsigned int layer_count, std::array<unsigned int, 8>& masks)
		{
			for (auto slot = 0u; slot < slots.stride; slot++)
			{
				auto extended = masks;
				extended[slots.mask] |= 0x80000000u >> slot;
				if (extended != masks && keeps_offsets(donor, make_target_layout(extended, layer_count)))
				{
					masks = extended;
					return true;
				}
			}

			return false;
		}

		void set_route(const source_material& material, const donor_techset& donor, const unsigned int layer_count, native_candidate& candidate)
		{
			constexpr layer_slots constant_slots{.source_first = 0x67, .source_stride = 0x0A, .first = 0x5A, .stride = 0x0B, .mask = 6, .texture = false};
			constexpr layer_slots texture_slots{.source_first = 0x52, .source_stride = 0x0E, .first = 0x47, .stride = 0x10, .mask = 7, .texture = true};
			candidate.layout = donor.masks.masks;
			while (true)
			{
				slot_route route{};
				route.layout = make_target_layout(candidate.layout, layer_count);
				const auto constants = route_slots(material.slots.constants, material.slots.layer_constants, donor.reserved.constants, constant_slots, route.layout, route.constants, route.layer_constants);
				if (constants && route_slots(material.slots.textures, material.slots.layer_textures, donor.reserved.textures, texture_slots, route.layout, route.textures, route.layer_textures))
				{
					candidate.route = std::move(route);
					return;
				}

				if (!add_layer_slot(donor, constants ? texture_slots : constant_slots, layer_count, candidate.layout))
				{
					throw std::runtime_error(std::format("the donor has too few {} slots", constants ? "texture" : "constant"));
				}
			}
		}

		native_candidate make_candidate(const source_material& material, const donor_techset& donor, const unsigned int layer_count)
		{
			native_candidate result{.donor = &donor};
			set_route(material, donor, layer_count, result);
			for (const auto& [index, lighting] : donor.lighting)
			{
				const auto& view = material.views[get_target_view(target::get_technique_type(donor.techset, index).value())];
				const auto& shader = view.function ? view : material.views.front();
				const auto cost = get_splice_cost(shader, lighting);
				if (!cost)
				{
					throw std::runtime_error("the donor has a different surface");
				}

				result.cost = std::max(result.cost, *cost);
				auto& program = result.programs[donor.techset->maskedTechniques[index]->shaders[target::MATERIAL_SHADER_PIXEL]->name.value];
				if (program.empty())
				{
					program = splice_shader(shader, lighting, result.route);
				}
			}

			return result;
		}

		shader_programs compile_programs(const shader_programs& sources)
		{
			std::map<std::uint64_t, std::future<std::string>> pending;
			for (const auto& [name, source] : sources)
			{
				pending.emplace(name, std::async(std::launch::async, [&source] { return dxil::optimize(source); }));
			}

			shader_programs programs;
			for (auto& [name, program] : pending)
			{
				programs.emplace(name, program.get());
			}

			return programs;
		}

		std::optional<native_techset> make_native_techset(const MaterialTechniqueSet& techset, const Material& asset, const target::Material& converted, const bool has_stock, const std::string& key)
		{
			std::set<std::string> errors;
			const auto material = read_source_material(techset, make_source_layout(asset.bufferLayout), errors);
			std::vector<native_candidate> candidates;
			for (auto* donor : material.views.front().function ? find_donors(techset, converted) : std::vector<donor_techset*>{})
			{
				if (candidates.size() == donor_limit || (!candidates.empty() && candidates.back().cost < 100))
				{
					break;
				}

				if (donor->masks.layer_count > asset.bufferLayout.layerCount || !is_loaded(*donor, errors))
				{
					continue;
				}

				try
				{
					candidates.emplace_back(make_candidate(material, *donor, asset.bufferLayout.layerCount));
				}
				catch (const std::exception& error)
				{
					errors.emplace(error.what());
				}
			}

			if (has_stock && std::erase_if(candidates, [](const native_candidate& candidate) { return candidate.cost >= 100; }))
			{
				errors.emplace("the donor has no input for each surface value");
			}

			std::ranges::stable_sort(candidates, {}, &native_candidate::cost);
			for (const auto& candidate : candidates)
			{
				try
				{
					native_techset result{.name = std::format("sat_t10_{:016x}", bare_hash(target::xhash(key).value)),
						.donor = bare_hash(candidate.donor->techset->name.value), .route = candidate.route, .layout = candidate.layout};
					dump_techset(*candidate.donor, result.name, compile_programs(candidate.programs), is_source_two_sided(techset), has_source_decal_offset(techset));
					if (candidate.cost >= 100)
					{
						ZONETOOL_WARNING("techset \"%s\": the SAT lighting shader has no input for %zu surface values", xhash_name(techset.name).data(), candidate.cost / 100);
					}

					return result;
				}
				catch (const std::exception& error)
				{
					errors.emplace(error.what());
				}
			}

			std::string reasons;
			for (const auto& error : errors)
			{
				reasons += (reasons.empty() ? "" : "; ") + error;
			}

			ZONETOOL_WARNING("techset \"%s\": no native SAT shader (%s)", xhash_name(techset.name).data(), reasons.empty() ? "no lighting donor" : reasons.data());
			return {};
		}
	}

	const MaterialTechniqueSet* find_source_techset(const Material& asset)
	{
		const auto* techset = asset.techniqueSet;
		if (techset && !techset->maskedTechniques)
		{
			techset = static_cast<const MaterialTechniqueSet*>(db_find_asset(ASSET_TYPE_TECHNIQUE_SET, get_asset_name(ASSET_TYPE_TECHNIQUE_SET, techset)));
		}

		return techset && techset->maskedTechniques ? techset : nullptr;
	}

	bool has_decal_offset(const Material& asset)
	{
		const auto* techset = find_source_techset(asset);
		return techset && has_source_decal_offset(*techset);
	}

	std::string get_decal_techset_name(const std::uint64_t donor)
	{
		return std::format("t10_sat_decal_{:016x}", donor);
	}

	void dump_decal_techset(const target::MaterialTechniqueSet& techset, database& owner)
	{
		dump_techset({.owner = &owner, .techset = &techset}, get_decal_techset_name(bare_hash(techset.name.value)), {}, false, true);
	}

	const native_techset* find_native_techset(const Material& asset, const target::Material& converted)
	{
		const auto* techset = utils::flags::has_flag("stock_techsets") ? nullptr : find_source_techset(asset);
		if (!techset || find_lit_shaders(*techset).empty())
		{
			return nullptr;
		}

		const auto has_stock = techset_catalog::has_same_layout(asset, converted);
		auto key = std::format("{}_{:016x}_{}_{:d}", xhash_name(techset->name), static_cast<std::uint64_t>(converted.unknown18), asset.bufferLayout.layerCount, has_stock);
		for (const auto word : get_layout(converted).masks)
		{
			key += std::format("_{:x}", word);
		}

		if (is_source_two_sided(*techset))
		{
			key += "_2s";
		}

		if (has_source_decal_offset(*techset))
		{
			key += "_decal";
		}

		const auto [entry, added] = native_techsets.try_emplace(key);
		if (added)
		{
			if (!library)
			{
				load_library();
			}

			entry->second = make_native_techset(*techset, asset, converted, has_stock, key);
		}

		return entry->second ? &*entry->second : nullptr;
	}

	void finish(std::string& rows, std::string& region_rows)
	{
		if (!native_techsets.empty())
		{
			const auto count = std::ranges::count_if(native_techsets, [](const auto& entry) { return entry.second.has_value(); });
			ZONETOOL_INFO("%zu of %zu techsets with T10 shaders are native", static_cast<std::size_t>(count), native_techsets.size());
		}

		rows += std::exchange(dumped_rows, {});
		region_rows += std::exchange(dumped_region_rows, {});
		native_techsets.clear();
		library.reset();
	}
}
