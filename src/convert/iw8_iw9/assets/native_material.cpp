#include <std_include.hpp>

#include "../include.hpp"
#include "native_material.hpp"

#include <formats/shaders/dxil_rebind.hpp>
#include <game.hpp>
#include <io/game_files.hpp>
#include <parallel.hpp>

namespace zonetool::iw9
{
	const game& definition();
}

namespace zonetool::iw8::converter::iw9::material
{
	namespace
	{
		namespace target = zonetool::iw9;

		std::unique_ptr<donor_library> library;
		std::unordered_map<std::string, std::optional<native_material>> native_materials;

		std::uint64_t hash_value(const target::XHash hash)
		{
			return hash.value & 0x7FFFFFFFFFFFFFFF;
		}

		template <typename T>
		T* copy_array(const T* data, const std::size_t count, utils::memory::allocator& allocator)
		{
			auto* result = allocator.allocate_array<T>(count);
			std::memcpy(result, data, count * sizeof(T));
			return result;
		}

		void load_library(const char* techset_zone)
		{
			library = std::make_unique<donor_library>();
			library->assets = db_create();
			dxil::load_compiler(iw9_folder());

			auto previous_files = game_files::exchange(target::definition().open_files(iw9_folder()));
			const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });
			db_scope scope(*library->assets);
			library->zone = load_iw9_zone(techset_zone);
			if (!library->zone)
			{
				return;
			}

			for (const auto& asset : library->zone->assets)
			{
				if (!asset.referenced && asset.type == target::ASSET_TYPE_TECHNIQUE_SET)
				{
					const auto* techset = static_cast<const target::MaterialTechniqueSet*>(asset.header);
					library->techsets.emplace(hash_value(techset->name), techset);
				}
			}
		}

		bool reads_material(const target::MaterialTechnique* technique, const target::MaterialShaderStageFlags stage)
		{
			constexpr auto persistent_buffer = 6;
			constexpr auto material_buffer = 37;
			for (auto i = 0; i < technique->argCount; i++)
			{
				const auto& argument = technique->args[i];
				if (argument.type == persistent_buffer && argument.dest == material_buffer && argument.shader & stage)
				{
					return true;
				}
			}

			return false;
		}

		const lighting_entry& get_lighting_shader(const target::MaterialPixelShader* shader)
		{
			const auto [entry, added] = library->lighting.try_emplace(shader);
			if (added)
			{
				try
				{
					const auto& program = shader->prog.loadDef;
					if (!program.program)
					{
						throw std::runtime_error("the lighting shader is not in the zone");
					}

					entry->second.shader = read_lighting_shader({program.program, program.programSize});
				}
				catch (const std::exception& error)
				{
					entry->second.error = error.what();
				}
			}

			return entry->second;
		}

		bool is_lighting_type(const unsigned int donor_type, const unsigned int type)
		{
			constexpr auto vertex_color = 0x2u;
			const auto model = (type & 0xFFF00000) == 0 && type >= target::MTL_TYPE_MODEL;
			return donor_type == type || (model && donor_type == (type & ~vertex_color)); // model shaders always have COLOR
		}

		std::vector<native_donor> find_donors(const native_query& query, const std::vector<stock_material>& stock_materials)
		{
			std::vector<native_donor> donors;
			std::unordered_set<std::uint64_t> added;
			for (const auto& stock : stock_materials)
			{
				const auto techset = library->techsets.find(stock.techset);
				const auto flags = std::ranges::find(stock.constants, target::MATERIAL_CONSTANT_LAYER_COUNT, &target::MaterialConstantDef::index);
				if (techset == library->techsets.end() || flags == stock.constants.end() || !is_lighting_type(stock.material_type, query.material_type)
					|| stock.camera_region != query.camera_region || stock.two_sided != query.two_sided || stock.sky || stock.has_glass_parms)
				{
					continue;
				}

				if (added.emplace(stock.techset).second)
				{
					donors.push_back({&stock, techset->second, static_cast<std::size_t>(flags - stock.constants.begin())});
				}
			}

			std::ranges::stable_sort(donors, {}, [&](const native_donor& donor)
			{
				return std::tuple(donor.stock->alpha_test, donor.stock->has_fade, donor.stock->wind, std::abs(donor.stock->layer_count - query.layer_count));
			});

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

		void dump_pixel_shader(const target::MaterialPixelShader* donor, const std::string& name, std::string program, utils::memory::allocator& allocator,
			target::MaterialTechnique* technique)
		{
			const auto hash = get_program_hash(program);
			auto* shader = copy_array(donor, 1, allocator);
			shader->name.value = hash_value(target::xhash(name));
			shader->debugName = "";
			shader->prog.shader = nullptr;
			shader->prog.loadDef.program = program.data();
			shader->prog.loadDef.programSize = static_cast<unsigned int>(program.size());
			std::memcpy(reinterpret_cast<char*>(&shader->prog.loadDef) + 12, &hash, sizeof(hash));
			target::pixel_shader::dump(shader);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_PIXELSHADER), target::xhash_name(shader->name));
			technique->pixelShader = shader;
		}

		void dump_techset(const native_donor& donor, const std::string& name, const std::map<std::size_t, std::string>& programs, const bool decal)
		{
			utils::memory::allocator allocator;
			const auto count = target::get_technique_count(donor.techset);
			auto* techset = copy_array(donor.techset, 1, allocator);
			techset->name.value = hash_value(target::xhash(name));
			techset->maskedTechniques = copy_array(donor.techset->maskedTechniques, count, allocator);
			for (std::size_t i = 0; i < count; i++)
			{
				const auto* source = donor.techset->maskedTechniques[i];
				if (!source)
				{
					continue;
				}

				const auto program = programs.find(i);
				const auto spliced = program != programs.end();
				const auto apply_decal = decal
					&& (source->stateBits.depthStencilRasterizerBits & target::GFX_RASTERIZER_OFFSET_MASK) != target::GFX_RASTERIZER_OFFSET_SHADOW
					&& (source->stateBits.blendBits & target::GFX_BLEND_NO_COLOR_WRITE) != target::GFX_BLEND_NO_COLOR_WRITE;
				const std::pair<target::XAssetType, const void*> stages[] =
				{
					{target::ASSET_TYPE_VERTEXSHADER, source->vertexShader},
					{target::ASSET_TYPE_HULLSHADER, source->hullShader},
					{target::ASSET_TYPE_DOMAINSHADER, source->domainShader},
					{target::ASSET_TYPE_PIXELSHADER, spliced ? nullptr : source->pixelShader},
				};

				for (const auto& [type, shader] : stages)
				{
					if (shader)
					{
						library->used_shaders.emplace(target::get_asset_name(type, shader));
					}
				}

				if (!spliced && !apply_decal)
				{
					continue;
				}

				auto* technique = copy_array(source, 1, allocator);
				technique->name.value = hash_value(target::xhash(std::format("{}_t{}", name, i)));
				if (apply_decal)
				{
					technique->stateBits.depthStencilRasterizerBits =
						(technique->stateBits.depthStencilRasterizerBits & ~static_cast<std::uint64_t>(target::GFX_RASTERIZER_OFFSET_MASK))
						| target::GFX_RASTERIZER_OFFSET_DECAL;
				}
				if (spliced)
				{
					dump_pixel_shader(source->pixelShader, std::format("{}_ps_{}", name, i), program->second, allocator, technique);
				}
				const auto states = static_cast<std::size_t>(technique->pipelineStateInputLayoutCount) * technique->renderTargetFormatCount;
				technique->pipelineStates = states ? allocator.allocate_array<target::Packed128>(states) : nullptr;
				for (std::size_t state = 0; state < states; state++)
				{
					technique->pipelineStates[state].p0 = hash_value(target::xhash(std::format("{}_pso_{}_{}", name, i, state)));
				}

				techset->maskedTechniques[i] = technique;
			}

			target::technique_set::dump(techset);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_TECHNIQUE_SET), target::xhash_name(techset->name));
		}

		std::map<std::size_t, std::string> splice_techniques(const material_shader& material, const native_donor& donor)
		{
			struct splice_job
			{
				std::size_t index;
				const lighting_shader* lighting;
				std::string program;
			};

			std::vector<splice_job> jobs;
			std::unordered_map<const target::MaterialPixelShader*, std::size_t> shader_to_job;
			std::vector<std::pair<std::size_t, std::size_t>> index_to_job;

			for (std::size_t i = 0; i < target::get_technique_count(donor.techset); i++)
			{
				const auto* technique = donor.techset->maskedTechniques[i];
				if (!technique)
				{
					continue;
				}

				if (reads_material(technique, target::MTL_SHADER_STAGE_VS))
				{
					throw std::runtime_error("the vertex shader reads the material");
				}

				if (!technique->pixelShader || !reads_material(technique, target::MTL_SHADER_STAGE_PS))
				{
					continue;
				}

				const auto& lighting = get_lighting_shader(technique->pixelShader);
				if (!lighting.shader)
				{
					throw std::runtime_error(lighting.error);
				}

				const auto [it, inserted] = shader_to_job.try_emplace(technique->pixelShader, jobs.size());
				if (inserted)
				{
					jobs.push_back({i, &*lighting.shader, {}});
				}
				index_to_job.emplace_back(i, it->second);
			}

			if (jobs.empty())
			{
				throw std::runtime_error("the donor has no lighting shader");
			}

			std::mutex err_mutex;
			std::exception_ptr first_error;
			zonetool::parallel::for_each(jobs.size(), 1, [&](const std::size_t begin, const std::size_t end)
			{
				for (std::size_t j = begin; j < end; j++)
				{
					try
					{
						jobs[j].program = splice_shader(material, *jobs[j].lighting, donor.lighting_flags_row);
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

		const MaterialTechnique* find_lit_technique(const MaterialTechniqueSet* techset)
		{
			for (std::size_t i = 0; techset->maskedTechniques && i < get_technique_count(techset); i++)
			{
				if (get_technique_type(techset, i) == TECHNIQUE_LIT_FORWARDPLUS_BITMASK)
				{
					return techset->maskedTechniques[i];
				}
			}

			return nullptr;
		}

		std::optional<native_material> make_native_material(const MaterialTechniqueSet* techset, const native_query& query, const std::vector<stock_material>& stock_materials)
		{
			const auto* technique = find_lit_technique(techset);
			if (!technique || !technique->pixelShader || !technique->pixelShader->prog.loadDef.program)
			{
				return std::nullopt;
			}

			std::set<std::string> errors;
			try
			{
				const auto material = read_material_shader(technique);
				for (const auto& donor : find_donors(query, stock_materials))
				{
					try
					{
						const auto programs = splice_techniques(material, donor);
						const auto name = std::format("iw8_iw9_{}{}{}", techset->name, query.two_sided ? "_2s" : "", query.decal ? "_decal" : "");
						dump_techset(donor, name, programs, query.decal);
						for (const auto constant : material.dropped_constants)
						{
							ZONETOOL_WARNING("techset \"%s\": the light term of material constant %u is not converted", techset->name, static_cast<unsigned int>(constant));
						}

						native_material result{*donor.stock, material.textures, material.constants, donor.stock->constants[donor.lighting_flags_row]};
						result.stock.techset = hash_value(target::xhash(name));
						result.stock.techset_common = false;
						result.stock.textures.clear();
						result.stock.constants.clear();
						return result;
					}
					catch (const std::exception& error)
					{
						errors.emplace(error.what());
					}
				}
			}
			catch (const std::exception& error)
			{
				errors.emplace(error.what());
			}

			std::string reasons;
			for (const auto& error : errors)
			{
				reasons += (reasons.empty() ? "" : "; ") + error;
			}

			ZONETOOL_WARNING("techset \"%s\": no native IW9 shader, a stock techset replaces it (%s)", techset->name,
				reasons.empty() ? "no lighting donor" : reasons.data());
			return std::nullopt;
		}

		void set_slot(std::uint32_t (&mask)[3], const unsigned char index)
		{
			if (index < 96)
			{
				mask[index / 32] |= 0x80000000u >> (index % 32);
			}
		}
	}

	const native_material* find_native_material(const Material* asset, const native_query& query, const std::vector<stock_material>& stock_materials, const char* techset_zone)
	{
		const auto* techset = asset->techniqueSet;
		if (!techset || !techset->name || std::string_view(techset->name).find("_rpl_") == std::string_view::npos)
		{
			return nullptr; // TODO: alpha test, blend and decal techsets still use stock techsets
		}

		if (const auto* loaded = static_cast<const MaterialTechniqueSet*>(db_find_asset(ASSET_TYPE_TECHNIQUE_SET, techset->name)))
		{
			techset = loaded;
		}

		const auto key = std::format("{}{}{}", techset->name, query.two_sided ? "_2s" : "", query.decal ? "_decal" : "");
		const auto [entry, added] = native_materials.try_emplace(key);
		if (added)
		{
			if (!library)
			{
				load_library(techset_zone);
			}

			entry->second = make_native_material(techset, query, stock_materials);
		}

		return entry->second ? &*entry->second : nullptr;
	}

	void finish_native_materials(const shader_dumper& dump_shaders)
	{
		if (library && library->zone)
		{
			dump_shaders(*library->zone, library->used_shaders);
			const auto count = std::ranges::count_if(native_materials, [](const auto& entry) { return entry.second.has_value(); });
			ZONETOOL_INFO("%zu of %zu opaque techsets use native IW8 shaders", static_cast<std::size_t>(count), native_materials.size());
		}

		native_materials.clear();
		library.reset();
	}

	void set_slot_masks(target::Material* material)
	{
		for (auto i = 0; i < material->constantCount; i++)
		{
			set_slot(material->constantMask, material->constantTable[i].index);
		}

		for (auto i = 0; i < material->textureCount; i++)
		{
			set_slot(material->textureMask, material->textureTable[i].index);
		}
	}
}
