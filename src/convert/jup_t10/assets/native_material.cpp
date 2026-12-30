#include <std_include.hpp>

#include "../include.hpp"
#include "native_material.hpp"

#include <formats/shaders/dxil.hpp>
#include <formats/shaders/dxil_rebind.hpp>
#include <game.hpp>
#include <io/game_files.hpp>
#include <jup/xpak.hpp>
#include <parallel.hpp>
#include <t10/xpak.hpp>
#include <utils/flags.hpp>

namespace zonetool::t10
{
	const game& definition();
}

namespace zonetool::jup::converter::t10::material
{
	namespace
	{
		namespace target = zonetool::t10;

		std::unique_ptr<donor_library> library;
		std::unordered_map<std::string, std::optional<native_techset>> native_techsets;
		std::vector<std::string> dumped_techsets;

		template <typename T>
		T* copy_array(const T* data, const std::size_t count, utils::memory::allocator& allocator)
		{
			auto* result = allocator.allocate_array<T>(count);
			std::memcpy(result, data, count * sizeof(T));
			return result;
		}

		void load_library()
		{
			library = std::make_unique<donor_library>();
			dxil::load_compiler(t10_folder());
			for (const auto& name : {"techsets_mp_t10_nuketown", "techsets_mp_t10_sm_eclipse", "techsets_mp_t10_sm_vorkuta_mine", "techsets_mp_t10_sm_blitz",
				"code_post_gfx", "techsets_global_stream_cfwd_mp"})
			{
				if (!has_t10_zone(name))
				{
					continue;
				}

				const auto& zone = library->zones.emplace_back(load_t10_zone(name));
				for (const auto& asset : zone.zone->assets)
				{
					if (!asset.referenced && asset.type == target::ASSET_TYPE_TECHNIQUE_SET)
					{
						const auto* techset = static_cast<const target::MaterialTechniqueSet*>(asset.header);
						library->techsets.try_emplace(bare_hash(techset->name.value), donor_techset{.owner = zone.db.get(), .techset = techset});
					}
				}
			}
		}

		std::string read_container(const target::MaterialShader& shader)
		{
			const auto& load_def = shader.loadDef;
			const auto data = load_def.flags & target::SHADER_LOAD_DEF_RESIDENT ? std::string(load_def.program, load_def.programSize)
				: target::xpak::read(target::load_def_stream_key(load_def)).value_or("");
			const auto container = dxil::find_container(data);
			if (!container)
			{
				throw std::runtime_error("the donor shader has no program");
			}

			return std::string(*container);
		}

		bool has_program(const target::MaterialShader* shader)
		{
			return shader && shader->bytecodeSize;
		}

		bool is_lit_slot(const std::uint32_t slot)
		{
			switch (slot)
			{
			case target::TECHNIQUE_SLOT_LIT:
			case target::TECHNIQUE_SLOT_LIT_1:
			case target::TECHNIQUE_SLOT_LIT_2:
			case target::TECHNIQUE_SLOT_LIT_3:
			case target::TECHNIQUE_SLOT_LIT_4:
			case target::TECHNIQUE_SLOT_LIT_5:
				return true;
			default:
				return false;
			}
		}

		void add_slots(material_slots& slots, const material_slots& added)
		{
			slots.constants.insert(added.constants.begin(), added.constants.end());
			slots.textures.insert(added.textures.begin(), added.textures.end());
		}

		void load_donor(donor_techset& donor, const target::MaterialBufferLayout& layout)
		{
			donor.layout = make_target_layout(layout);
			std::set<std::uint64_t> added;
			for (std::size_t i = 0; i < target::get_technique_count(donor.techset); i++)
			{
				const auto* technique = donor.techset->maskedTechniques[i];
				const auto* shader = technique ? technique->shaders[target::MATERIAL_SHADER_PIXEL] : nullptr;
				if (shader && is_lit_slot(target::get_technique_type(donor.techset, i).value()))
				{
					added.emplace(shader->name.value);
				}
			}

			for (std::size_t i = 0; i < target::get_technique_count(donor.techset); i++)
			{
				const auto* technique = donor.techset->maskedTechniques[i];
				if (!technique)
				{
					continue;
				}

				const auto lit = is_lit_slot(target::get_technique_type(donor.techset, i).value());
				for (auto stage = 0u; stage < std::size(technique->shaders); stage++)
				{
					const auto* shader = technique->shaders[stage];
					if (!has_program(shader))
					{
						continue;
					}

					if (lit && stage == target::MATERIAL_SHADER_PIXEL)
					{
						const auto& entry = donor.lighting.emplace(i, read_lighting_shader(read_container(*shader), donor.layout)).first->second;
						add_slots(donor.reserved, entry.slots);
					}
					else if (added.emplace(shader->name.value).second)
					{
						add_slots(donor.kept, read_material_slots(read_container(*shader), donor.layout));
					}
				}
			}

			add_slots(donor.reserved, donor.kept);
			if (donor.lighting.empty())
			{
				throw std::runtime_error("the donor has no lighting shader");
			}
		}

		std::uint64_t convert_vertex_type(const std::uint64_t type)
		{
			switch (type)
			{
			case 8:
				return target::MATERIAL_VERTEX_TYPE_9;
			case 10:
				return target::MATERIAL_VERTEX_TYPE_16;
			case 11:
				return target::MATERIAL_VERTEX_TYPE_17;
			default:
				return type;
			}
		}

		bool has_source_alpha_blend(const MaterialTechniqueSet* techset)
		{
			for (std::size_t i = 0; techset->maskedTechniques && i < get_technique_count(techset); i++)
			{
				const auto* technique = techset->maskedTechniques[i];
				const auto slot = get_technique_type(techset, i).value();
				if (technique && slot >= TECHNIQUE_SLOT_LIT && slot <= TECHNIQUE_SLOT_LIT_LAST
					&& static_cast<unsigned int>(technique->stateBits.blendBits) != 0)
				{
					return true;
				}
			}

			return false;
		}

		bool has_target_alpha_blend(const target::MaterialTechniqueSet* techset)
		{
			for (std::size_t i = 0; techset->maskedTechniques && i < target::get_technique_count(techset); i++)
			{
				const auto* technique = techset->maskedTechniques[i];
				const auto slot = target::get_technique_type(techset, i).value();
				if (technique && slot == target::TECHNIQUE_SLOT_LIT_BLEND)
				{
					return true;
				}

				if (technique && is_lit_slot(slot) && static_cast<unsigned int>(technique->stateBits.blendBits) != 0)
				{
					return true;
				}
			}

			return false;
		}

		bool is_source_two_sided(const MaterialTechniqueSet* techset)
		{
			auto found_lit = false;
			for (std::size_t i = 0; techset->maskedTechniques && i < get_technique_count(techset); i++)
			{
				const auto* technique = techset->maskedTechniques[i];
				const auto slot = get_technique_type(techset, i).value();
				if (!technique || slot < TECHNIQUE_SLOT_LIT || slot > TECHNIQUE_SLOT_LIT_LAST)
				{
					continue;
				}

				found_lit = true;
				if ((technique->stateBits.depthStencilRasterizerBits & GFX_RASTERIZER_CULL_MASK) == GFX_RASTERIZER_CULL_NONE)
				{
					return true;
				}
			}

			return !found_lit && techset->maskedTechniques && get_technique_count(techset) && techset->maskedTechniques[0]
				&& (techset->maskedTechniques[0]->stateBits.depthStencilRasterizerBits & GFX_RASTERIZER_CULL_MASK) == GFX_RASTERIZER_CULL_NONE;
		}

		bool has_source_decal_offset(const MaterialTechniqueSet* techset)
		{
			for (std::size_t i = 0; techset->maskedTechniques && i < get_technique_count(techset); i++)
			{
				const auto* technique = techset->maskedTechniques[i];
				if (technique && (technique->stateBits.depthStencilRasterizerBits & GFX_RASTERIZER_OFFSET_MASK) == GFX_RASTERIZER_OFFSET_DECAL)
				{
					return true;
				}
			}

			return false;
		}

		bool is_same_class(const MaterialTechniqueSet* source, const std::uint32_t flags, const target::MaterialTechniqueSet* donor)
		{
			return (donor->unknown8 & ~static_cast<std::uint64_t>(target::TECHSET_FLAG_SKINNED)) == source->unknown8 && donor->unknown10 == flags
				&& donor->vertexType == convert_vertex_type(source->unknown10 >> 32)
				&& has_target_alpha_blend(donor) == has_source_alpha_blend(source);
		}

		std::vector<donor_techset*> find_donors(const MaterialTechniqueSet* techset, const std::uint32_t flags, const donor_material_list& materials, std::set<std::string>& errors)
		{
			std::vector<donor_techset*> donors;
			std::unordered_set<std::uint64_t> added;
			for (const auto* material : materials)
			{
				const auto entry = material ? library->techsets.find(bare_hash(material->techniqueSet->name.value)) : library->techsets.end();
				if (entry == library->techsets.end() || !added.emplace(entry->first).second || !is_same_class(techset, flags, entry->second.techset))
				{
					continue;
				}

				auto& donor = entry->second;
				if (!std::exchange(donor.loaded, true))
				{
					try
					{
						db_scope scope(*donor.owner);
						load_donor(donor, material->bufferLayout);
					}
					catch (const std::exception& error)
					{
						donor.error = error.what();
					}
				}

				if (donor.error.empty())
				{
					donors.emplace_back(&donor);
				}
				else
				{
					errors.emplace(donor.error);
				}
			}

			return donors;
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

		void set_pixel_shader(target::MaterialTechnique* technique, const std::string& name, const std::string& container, utils::memory::allocator& allocator)
		{
			target::GfxShaderProgramHeader header{};
			header.program = static_cast<std::uint64_t>(-4);
			header.programSize = static_cast<unsigned int>(container.size());
			const auto size = sizeof(header) + container.size();
			auto* program = allocator.allocate_array<char>(size);
			std::memcpy(program, &header, sizeof(header));
			std::memcpy(program + sizeof(header), container.data(), container.size());

			auto*& shader = technique->shaders[target::MATERIAL_SHADER_PIXEL];
			shader = copy_array(shader, 1, allocator);
			shader->name.value = bare_hash(target::xhash(name).value);
			shader->bytecodeSize = header.programSize;
			shader->programHash = get_program_hash(container);
			shader->loadDef.program = program;
			shader->loadDef.programSize = static_cast<unsigned int>(size);
			shader->loadDef.flags = target::SHADER_LOAD_DEF_RESIDENT;
		}

		std::map<std::size_t, std::string> share_programs(const donor_techset& donor, const std::map<std::size_t, std::string>& programs)
		{
			std::map<std::uint64_t, std::string> shared;
			for (const auto& [index, program] : programs)
			{
				shared.try_emplace(donor.techset->maskedTechniques[index]->shaders[target::MATERIAL_SHADER_PIXEL]->name.value, program);
			}

			auto result = programs;
			for (std::size_t i = 0; i < target::get_technique_count(donor.techset); i++)
			{
				const auto* technique = donor.techset->maskedTechniques[i];
				const auto* shader = technique ? technique->shaders[target::MATERIAL_SHADER_PIXEL] : nullptr;
				if (const auto entry = shader ? shared.find(shader->name.value) : shared.end(); entry != shared.end())
				{
					result.try_emplace(i, entry->second);
				}
			}

			return result;
		}

		std::string dump_techset(const donor_techset& donor, const std::string& name, const std::map<std::size_t, std::string>& programs, const bool two_sided, const bool decal)
		{
			utils::memory::allocator allocator;
			const auto count = static_cast<std::size_t>(target::get_technique_count(donor.techset));
			auto* techset = copy_array(donor.techset, 1, allocator);
			techset->name.value = bare_hash(target::xhash(name).value);
			techset->maskedTechniques = copy_array(donor.techset->maskedTechniques, count, allocator);
			const auto shared = share_programs(donor, programs);
			for (std::size_t index = 0; index < count; index++)
			{
				auto*& technique = techset->maskedTechniques[index];
				if (!technique)
				{
					continue;
				}

				const auto program = shared.find(index);
				const auto spliced = program != shared.end();
				const auto clear_cull = two_sided && (technique->stateBits.depthStencilRasterizerBits & target::GFX_RASTERIZER_CULL_MASK) != target::GFX_RASTERIZER_CULL_NONE;
				const auto apply_decal = decal
					&& (technique->stateBits.depthStencilRasterizerBits & target::GFX_RASTERIZER_OFFSET_MASK) != target::GFX_RASTERIZER_OFFSET_SHADOW
					&& (technique->stateBits.blendBits & target::GFX_BLEND_NO_COLOR_WRITE) != target::GFX_BLEND_NO_COLOR_WRITE;
				if (!spliced && !clear_cull && !apply_decal)
				{
					continue;
				}

				technique = copy_array(technique, 1, allocator);
				technique->name.value = bare_hash(target::xhash(std::format("{}_t{}", name, index)).value);
				if (spliced)
				{
					set_pixel_shader(technique, std::format("{}_ps_{}", name, index), program->second, allocator);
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
					technique->pipelineStates[state].p0 = bare_hash(target::xhash(std::format("{}_pso_{}_{}", name, index, state)).value);
				}
			}

			db_scope scope(*donor.owner);
			target::technique_set::dump(techset);
			return target::get_asset_name(target::ASSET_TYPE_TECHNIQUE_SET, techset);
		}

		slot_set read_table(const unsigned short* entries, const unsigned char count)
		{
			slot_set slots;
			for (auto i = 0; entries && i < count; i++)
			{
				slots.emplace(static_cast<unsigned char>(entries[i] & 0xFF));
			}

			return slots;
		}

		bool is_resident(const MaterialPixelShader* shader)
		{
			return (shader->prog.loadDef.flags & SHADER_LOAD_DEF_RESIDENT) != 0;
		}

		const MaterialPixelShader* get_lit_shader(const MaterialTechniqueSet* techset, const std::size_t index)
		{
			const auto* technique = techset->maskedTechniques[index];
			const auto slot = get_technique_type(techset, index).value();
			const auto* shader = technique && slot >= TECHNIQUE_SLOT_LIT && slot <= TECHNIQUE_SLOT_LIT_LAST ? technique->pixelShader : nullptr;
			return shader && (!is_resident(shader) || shader->prog.loadDef.program) ? shader : nullptr;
		}

		std::string read_source_container(const MaterialPixelShader* shader)
		{
			const auto& load_def = shader->prog.loadDef;
			const auto data = is_resident(shader) ? std::string(load_def.program, load_def.programSize)
				: zonetool::jup::xpak::read(load_def_stream_key(load_def)).value_or("");
			const auto container = dxil::find_container(data);
			if (!container)
			{
				throw std::runtime_error("the source shader has no program");
			}

			return std::string(*container);
		}

		const MaterialTechniqueSet* find_source_techset(const Material* asset)
		{
			const auto* techset = asset->techniqueSet;
			if (!techset || !techset->maskedTechniques)
			{
				techset = techset ? static_cast<const MaterialTechniqueSet*>(db_find_asset(ASSET_TYPE_TECHNIQUE_SET, get_asset_name(ASSET_TYPE_TECHNIQUE_SET, techset))) : nullptr;
			}

			return techset && techset->maskedTechniques ? techset : nullptr;
		}

		const MaterialTechnique* find_additive_technique(const MaterialTechniqueSet* techset, const buffer_layout& layout)
		{
			for (std::size_t i = 0; i < get_technique_count(techset); i++)
			{
				const auto* shader = get_lit_shader(techset, i);
				if (!shader)
				{
					continue;
				}

				return is_additive_shader(read_source_container(shader), layout) ? techset->maskedTechniques[i] : nullptr;
			}

			return nullptr;
		}

		native_techset make_additive_techset(const donor_techset& donor, const MaterialTechnique* source, const std::string& name)
		{
			native_techset result{};
			result.route = make_slot_route(additive_slots, donor.kept, donor.layout);
			result.reserved = donor.kept;
			const auto program = dxil::compile_pixel_shader(make_additive_source(result.route));
			std::map<std::size_t, std::string> programs;
			for (const auto index : donor.lighting | std::views::keys)
			{
				if (donor.techset->maskedTechniques[index]->stateBits.blendBits != target::GFX_BLEND_PREMULTIPLIED)
				{
					throw std::runtime_error("the donor has no premultiplied blend");
				}

				programs.emplace(index, program);
			}

			dumped_techsets.emplace_back(dump_techset(donor, name, programs, (source->stateBits.depthStencilRasterizerBits & GFX_RASTERIZER_CULL_MASK) == GFX_RASTERIZER_CULL_NONE, false));
			return result;
		}

		std::vector<material_shader> read_material_shaders(const MaterialTechniqueSet* techset, const buffer_layout& layout, std::set<std::string>& errors)
		{
			std::vector<material_shader> materials;
			std::set<std::uint64_t> added;
			for (std::size_t i = 0; i < get_technique_count(techset); i++)
			{
				const auto* shader = get_lit_shader(techset, i);
				if (!shader || !added.emplace(shader->name.value).second)
				{
					continue;
				}

				try
				{
					materials.emplace_back(read_material_shader(read_source_container(shader), layout));
				}
				catch (const std::exception& error)
				{
					errors.emplace(error.what());
				}
			}

			return materials;
		}

		const material_shader& find_material_shader(const std::vector<material_shader>& materials, const lighting_shader& lighting)
		{
			const auto material = std::ranges::find_if(materials, [&](const material_shader& entry) { return has_lighting_fields(entry, lighting); });
			if (material == materials.end())
			{
				throw std::runtime_error("the source has no shader with the surface fields of the donor");
			}

			return *material;
		}

		std::map<std::size_t, std::string> splice_techniques(const std::vector<material_shader>& materials, const donor_techset& donor, slot_route& route)
		{
			material_slots source_slots;
			for (const auto& lighting : donor.lighting | std::views::values)
			{
				add_slots(source_slots, find_material_shader(materials, lighting).slots);
			}

			route = make_slot_route(source_slots, donor.reserved, donor.layout);

			struct splice_job
			{
				const material_shader* material;
				const lighting_shader* lighting;
				std::string program;
			};

			std::vector<splice_job> jobs;
			std::unordered_map<std::uint64_t, std::size_t> shader_to_job;
			std::vector<std::pair<std::size_t, std::size_t>> index_to_job;
			for (const auto& entry : donor.lighting)
			{
				const auto& lighting = entry.second;
				const auto name_hash = donor.techset->maskedTechniques[entry.first]->shaders[target::MATERIAL_SHADER_PIXEL]->name.value;
				const auto [it, inserted] = shader_to_job.try_emplace(name_hash, jobs.size());
				if (inserted)
				{
					jobs.push_back({&find_material_shader(materials, lighting), &lighting, {}});
				}
				index_to_job.emplace_back(entry.first, it->second);
			}

			std::mutex err_mutex;
			std::exception_ptr first_error;
			zonetool::parallel::for_each(jobs.size(), 1, [&](const std::size_t begin, const std::size_t end)
			{
				for (std::size_t j = begin; j < end; j++)
				{
					try
					{
						jobs[j].program = splice_shader(*jobs[j].material, *jobs[j].lighting, route);
					}
					catch (...)
					{
						std::lock_guard lock(err_mutex);
						if (!first_error)
						{
							first_error = std::current_exception();
						}
					}
				}
			});

			if (first_error)
			{
				std::rethrow_exception(first_error);
			}

			std::map<std::size_t, std::string> programs;
			for (const auto& [index, job_idx] : index_to_job)
			{
				programs.emplace(index, jobs[job_idx].program);
			}

			return programs;
		}

		unsigned int get_layer_count(const slot_route& route)
		{
			auto count = 0u;
			for (const auto slot : route.constants | std::views::values)
			{
				count = std::max(count, slot >= target::MATERIAL_SLOT_LAYER_CONSTANT ? (slot - target::MATERIAL_SLOT_LAYER_CONSTANT) / target::MATERIAL_LAYER_CONSTANT_COUNT + 1u : 0u);
			}

			for (const auto slot : route.textures | std::views::values)
			{
				count = std::max(count, slot >= target::MATERIAL_SLOT_LAYER_TEXTURE ? (slot - target::MATERIAL_SLOT_LAYER_TEXTURE) / target::MATERIAL_LAYER_TEXTURE_COUNT + 1u : 0u);
			}

			return count;
		}

		std::optional<native_techset> make_native_techset(const MaterialTechniqueSet* techset, const material_slots& slots, const std::uint32_t flags,
			const donor_material_list& donors, const std::string& key)
		{
			std::set<std::string> errors;
			const auto layout = make_source_layout(slots.constants, slots.textures);
			const auto* additive = find_additive_technique(techset, layout);
			const auto materials = additive ? std::vector<material_shader>{} : read_material_shaders(techset, layout, errors);
			if (additive || !materials.empty())
			{
				if (!library->t10_files)
				{
					library->t10_files = target::definition().open_files(t10_folder());
				}
				auto previous_files = game_files::exchange(std::move(library->t10_files));
				const auto _ = gsl::finally([&previous_files] { library->t10_files = game_files::exchange(std::move(previous_files)); });
				for (const auto* donor : find_donors(techset, flags, donors, errors))
				{
					try
					{
						native_techset result{};
						const auto name = std::format("jup_t10_{:016x}", bare_hash(target::xhash(key).value));
						if (additive)
						{
							result = make_additive_techset(*donor, additive, name);
						}
						else
						{
							const auto programs = splice_techniques(materials, *donor, result.route);
							dumped_techsets.emplace_back(dump_techset(*donor, name, programs, is_source_two_sided(techset), has_source_decal_offset(techset)));
							result.reserved = donor->reserved;
						}

						result.name = bare_hash(target::xhash(name).value);
						result.donor = bare_hash(donor->techset->name.value);
						result.layer_count = get_layer_count(result.route);
						return result;
					}
					catch (const std::exception& error)
					{
						errors.emplace(error.what());
					}
				}
			}

			std::string reasons;
			for (const auto& error : errors)
			{
				reasons += (reasons.empty() ? "" : "; ") + error;
			}

			ZONETOOL_WARNING("techset \"%s\": no native T10 shader (%s)", get_asset_name(ASSET_TYPE_TECHNIQUE_SET, techset).data(), reasons.empty() ? "no lighting donor" : reasons.data());
			return std::nullopt;
		}
	}

	bool has_native_shaders(const Material* asset)
	{
		const auto* techset = utils::flags::has_flag("stock_techsets") ? nullptr : find_source_techset(asset);
		for (std::size_t i = 0; techset && i < get_technique_count(techset); i++)
		{
			if (get_lit_shader(techset, i))
			{
				return true;
			}
		}

		return false;
	}

	bool has_decal_offset(const Material* asset)
	{
		const auto* techset = find_source_techset(asset);
		return techset && has_source_decal_offset(techset);
	}

	std::string get_decal_techset_name(const std::uint64_t donor)
	{
		return std::format("jup_t10_decal_{:016x}", donor);
	}

	std::string dump_decal_techset(const target::MaterialTechniqueSet* techset, database& owner)
	{
		return dump_techset({.owner = &owner, .techset = techset}, get_decal_techset_name(bare_hash(techset->name.value)), {}, false, true);
	}

	const native_techset* find_native_techset(const Material* asset, const std::uint32_t material_flags, const std::function<donor_material_list()>& get_donors)
	{
		const auto* techset = find_source_techset(asset);
		const material_slots slots{read_table(asset->unknown38, asset->unknown38Count), read_table(asset->unknown28, asset->unknown18Count)};
		auto key = get_asset_name(ASSET_TYPE_TECHNIQUE_SET, techset);
		for (const auto slot : slots.constants)
		{
			key += std::format("_c{}", slot);
		}

		for (const auto slot : slots.textures)
		{
			key += std::format("_t{}", slot);
		}

		if (is_source_two_sided(techset))
		{
			key += "_2s";
		}

		if (has_source_decal_offset(techset))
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

			entry->second = make_native_techset(techset, slots, material_flags, get_donors(), key);
		}

		return entry->second ? &*entry->second : nullptr;
	}

	std::string finish_native_techsets()
	{
		if (!native_techsets.empty())
		{
			const auto count = std::ranges::count_if(native_techsets, [](const auto& entry) { return entry.second.has_value(); });
			ZONETOOL_INFO("%zu of %zu techsets with JUP shaders are native", static_cast<std::size_t>(count), native_techsets.size());
		}

		std::string rows;
		for (const auto& name : dumped_techsets)
		{
			rows += std::format("techset,{}\n", name);
		}

		dumped_techsets.clear();
		native_techsets.clear();
		library.reset();
		return rows;
	}
}
