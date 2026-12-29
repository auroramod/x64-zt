#include <std_include.hpp>

#include "../include.hpp"
#include "native_material.hpp"

#include <formats/shaders/dxil.hpp>
#include <formats/shaders/dxil_rebind.hpp>
#include <game.hpp>
#include <io/game_files.hpp>
#include <parallel.hpp>

namespace zonetool::jup
{
	const game& definition();
}

namespace zonetool::iw9::converter::jup::material
{
	namespace
	{
		namespace target = zonetool::jup;

		std::unique_ptr<donor_library> library;
		std::unordered_map<std::string, std::optional<native_material>> native_materials;
		std::unordered_set<std::string> additive_techsets;

		std::uint64_t hash_value(const std::uint64_t hash)
		{
			return hash & 0x7FFFFFFFFFFFFFFF;
		}

		template <typename T>
		T* copy_array(const T* data, const std::size_t count, utils::memory::allocator& allocator)
		{
			auto* result = allocator.allocate_array<T>(count);
			std::memcpy(result, data, count * sizeof(T));
			return result;
		}

		template <typename F>
		void with_jup_files(const F& callback)
		{
			if (!library->jup_files)
			{
				library->jup_files = target::definition().open_files(jup_folder());
			}

			auto previous_files = game_files::exchange(std::move(library->jup_files));
			const auto _ = gsl::finally([&previous_files] { library->jup_files = game_files::exchange(std::move(previous_files)); });
			callback();
		}

		void load_library(const donor_materials& donors, const std::vector<std::string>& techset_zones)
		{
			library = std::make_unique<donor_library>();
			dxil::load_compiler(jup_folder());
			with_jup_files([&]
			{
				std::unordered_set<std::uint64_t> added;
				for (const auto& name : techset_zones)
				{
					const auto path = game_files::find_zone(name);
					if (!path)
					{
						continue;
					}

					donor_zone donor{db_create(), nullptr};
					db_scope scope(*donor.assets);
					donor.zone = target::load_zone(*path);
					if (!donor.zone)
					{
						continue;
					}

					for (const auto& asset : donor.zone->assets)
					{
						if (asset.referenced || asset.type != target::ASSET_TYPE_TECHNIQUE_SET)
						{
							continue;
						}

						const auto* techset = static_cast<const target::MaterialTechniqueSet*>(asset.header);
						const auto material = donors.find(hash_value(techset->name.value));
						if (material == donors.end() || !added.emplace(material->first).second)
						{
							continue;
						}

						auto& entry = library->techsets.emplace_back();
						entry.techset = techset;
						entry.material = &material->second;
						std::ranges::copy(material->second.constants | std::views::keys, std::back_inserter(entry.layout.constants));
						std::ranges::copy(material->second.textures | std::views::keys, std::back_inserter(entry.layout.textures));
					}

					library->zones.emplace_back(std::move(donor));
				}
			});
		}

		std::string read_container(const target::MaterialShaderProgram& program)
		{
			const auto& load_def = program.loadDef;
			const auto data = load_def.flags & target::SHADER_LOAD_DEF_RESIDENT ? std::string(load_def.program, load_def.programSize)
				: target::xpak::read(target::load_def_stream_key(load_def)).value_or("");
			const auto container = dxil::find_container(data);
			if (!container)
			{
				throw std::runtime_error("the donor shader has no program");
			}

			return std::string(*container);
		}

		void add_slots(material_slots& slots, const material_slots& added)
		{
			slots.constants.insert(added.constants.begin(), added.constants.end());
			slots.textures.insert(added.textures.begin(), added.textures.end());
		}

		template <typename Shader>
		void add_other_slots(donor_techset& donor, const Shader* shader)
		{
			if (shader && target::load_def_stream_key(shader->prog.loadDef))
			{
				add_slots(donor.other_slots, read_material_slots(read_container(shader->prog), donor.layout));
			}
		}

		void load_donor(donor_techset& donor)
		{
			for (std::size_t i = 0; i < target::get_technique_count(donor.techset); i++)
			{
				const auto* technique = donor.techset->maskedTechniques[i];
				if (!technique)
				{
					continue;
				}

				const auto slot = target::get_technique_type(donor.techset, i).value();
				const auto lit = slot >= target::TECHNIQUE_SLOT_LIT && slot <= target::TECHNIQUE_SLOT_LIT_LAST;
				if (lit && technique->pixelShader)
				{
					donor.lighting.emplace(i, read_lighting_shader(read_container(technique->pixelShader->prog), donor.layout));
				}
				else
				{
					add_other_slots(donor, technique->pixelShader);
				}

				add_other_slots(donor, technique->vertexShader);
				add_other_slots(donor, technique->hullShader);
				add_other_slots(donor, technique->domainShader);
			}

			if (donor.lighting.empty())
			{
				throw std::runtime_error("the donor has no lighting shader");
			}
		}

		std::set<std::string> read_input_names(const std::vector<dxil::signature_element>& inputs)
		{
			std::set<std::string> names;
			for (const auto& input : inputs)
			{
				if (!input.name.starts_with("SV_") && input.name != "GPU_PIPELINE_ID0" && input.name != "MATERIAL_DATA_OFFSET0"
					&& input.name != "PACKED_TRI_DATA0" && input.name != "TRANSIENT_INDEX0")
				{
					names.emplace(input.name);
				}
			}

			return names;
		}

		std::vector<donor_techset*> find_donors(const MaterialTechniqueSet* techset, const material_shader& material, std::set<std::string>& errors)
		{
			std::vector<donor_techset*> donors;
			for (auto& donor : library->techsets)
			{
				if (donor.techset->unknown8 != techset->unknown8 || donor.techset->unknown10 != techset->unknown10)
				{
					continue;
				}

				if (!std::exchange(donor.loaded, true))
				{
					try
					{
						with_jup_files([&] { load_donor(donor); });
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

			const auto inputs = read_input_names(material.inputs);
			std::ranges::stable_sort(donors, {}, [&](const donor_techset* donor)
			{
				const auto names = read_input_names(donor->lighting.begin()->second.inputs);
				std::vector<std::string> different;
				std::ranges::set_symmetric_difference(inputs, names, std::back_inserter(different));
				const auto textures = static_cast<int>(donor->layout.textures.size()) - static_cast<int>(material.layout.textures.size());
				return std::pair(different.size(), std::abs(textures));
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

		void set_pixel_shader(target::MaterialTechnique* technique, const std::string& name, const std::string& container, utils::memory::allocator& allocator)
		{
			target::GfxShaderProgramHeader header{};
			header.program = static_cast<std::uint64_t>(-4);
			header.programSize = static_cast<unsigned int>(container.size());
			const auto size = sizeof(header) + container.size();
			auto* program = allocator.allocate_array<char>(size);
			std::memcpy(program, &header, sizeof(header));
			std::memcpy(program + sizeof(header), container.data(), container.size());

			auto* shader = copy_array(technique->pixelShader, 1, allocator);
			shader->name.value = hash_value(target::xhash(name).value);
			shader->debugName = nullptr;
			shader->prog.bytecodeSize = header.programSize;
			shader->prog.unknown14 = get_program_hash(container);
			shader->prog.loadDef.program = program;
			shader->prog.loadDef.programSize = static_cast<unsigned int>(size);
			shader->prog.loadDef.flags = target::SHADER_LOAD_DEF_RESIDENT;
			technique->pixelShader = shader;
		}

		bool is_two_sided(const MaterialTechniqueSet* techset)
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

		void dump_techset(const donor_techset& donor, const std::string& name, const std::map<std::size_t, std::string>& programs, const bool two_sided, const bool decal)
		{
			utils::memory::allocator allocator;
			const auto count = static_cast<std::size_t>(target::get_technique_count(donor.techset));
			auto* techset = copy_array(donor.techset, 1, allocator);
			techset->name.value = hash_value(target::xhash(name).value);
			techset->maskedTechniques = copy_array(donor.techset->maskedTechniques, count, allocator);
			for (std::size_t index = 0; index < count; index++)
			{
				auto*& technique = techset->maskedTechniques[index];
				if (!technique)
				{
					continue;
				}

				const auto program = programs.find(index);
				const auto spliced = program != programs.end();
				const auto clear_cull = two_sided && (technique->stateBits.depthStencilRasterizerBits & target::GFX_RASTERIZER_CULL_MASK) != target::GFX_RASTERIZER_CULL_NONE;
				if (!spliced && !clear_cull)
				{
					continue;
				}

				technique = copy_array(technique, 1, allocator);
				technique->name.value = hash_value(target::xhash(std::format("{}_t{}", name, index)).value);
				if (spliced)
				{
					set_pixel_shader(technique, std::format("{}_ps_{}", name, index), program->second, allocator);
				}

				if (two_sided)
				{
					technique->stateBits.depthStencilRasterizerBits &= ~static_cast<std::uint64_t>(target::GFX_RASTERIZER_CULL_MASK);
				}

				const auto states = static_cast<std::size_t>(technique->pipelineStateInputLayoutCount) * technique->renderTargetFormatCount;
				technique->pipelineStates = states ? allocator.allocate_array<target::Packed128>(states) : nullptr;
				for (std::size_t state = 0; state < states; state++)
				{
					technique->pipelineStates[state].p0 = hash_value(target::xhash(std::format("{}_pso_{}_{}", name, index, state)).value);
				}
			}

			if (decal)
			{
				techset = make_decal_techset(techset, name, allocator);
			}

			target::technique_set::dump(techset);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_TECHNIQUE_SET), target::asset_name_string(techset->name));
		}

		std::string make_additive_source(const buffer_layout& layout) // TODO: the donor vertex shader has no vertex color
		{
			const auto constant_offset = [&](const unsigned char slot)
			{
				return sizeof(target::MaterialBufferLayout::constantMask) + sizeof(target::MaterialBufferLayout::textureMask) + 16 * (std::ranges::find(layout.constants, slot) - layout.constants.begin());
			};
			const auto texture_offset = sizeof(target::MaterialBufferLayout::constantMask) + sizeof(target::MaterialBufferLayout::textureMask) + 16 * layout.constants.size()
				+ 4 * (std::ranges::find(layout.textures, 0) - layout.textures.begin());

			return std::format("#define TINT_OFFSET {}\n#define UV_ANIM_OFFSET {}\n#define COLOR_OFFSET {}\n", constant_offset(4), constant_offset(8), texture_offset) + R"(
cbuffer scene : register(b3)
{
	float4 scene_data[399];
};

SamplerState material_samplers[4] : register(s7);
Texture2D<float4> bindless_textures[270336] : register(t0, space3);
ByteAddressBuffer material_data : register(t39, space1);

struct ps_input
{
	float4 position : SV_Position;
	nointerpolation uint4 pipeline_id : GPU_PIPELINE_ID0;
	float2 texcoords : TEXCOORDS0;
	float3 lmapcoords : LMAPCOORDS0;
	float3 normal : NORMAL0;
	float4 tangent : TANGENT0;
};

struct ps_output
{
	float4 target0 : SV_Target0;
	float4 target1 : SV_Target1;
};

ps_output ps_main(ps_input input)
{
	const uint base = input.pipeline_id.x;
	const float4 tint = asfloat(material_data.Load4(base + TINT_OFFSET));
	const float4 uv_anim = asfloat(material_data.Load4(base + UV_ANIM_OFFSET));
	const uint color_texture = material_data.Load(base + COLOR_OFFSET);

	const float time = scene_data[398].w;
	float s, c;
	sincos(time * uv_anim.z, s, c);
	const float2 offset = input.texcoords - 0.5;
	const float2 uv = float2(c * offset.x - s * offset.y, c * offset.y + s * offset.x) + 0.5 + uv_anim.xy * time;

	const float4 texel = bindless_textures[NonUniformResourceIndex(color_texture)].Sample(material_samplers[1], uv);
	const float3 color = texel.rgb * texel.a * tint.rgb * scene_data[22].x;
	if (max(color.r, max(color.g, color.b)) <= 0.000061)
	{
		discard;
	}

	ps_output output;
	output.target0 = float4(min(color, 32255.0), 0.0);
	output.target1 = float4(0.0, 0.0, 0.0, 0.0);
	return output;
}
)";
		}

		buffer_layout read_layout(const Material* asset)
		{
			std::set<unsigned char> constants;
			std::set<unsigned char> textures;
			for (auto i = 0; asset->constantTable && i < asset->constantCount; i++)
			{
				constants.emplace(asset->constantTable[i].index);
			}

			for (auto i = 0; asset->textureTable && i < asset->textureCount; i++)
			{
				textures.emplace(asset->textureTable[i].index);
			}

			return {{constants.begin(), constants.end()}, {textures.begin(), textures.end()}};
		}

		std::vector<material_shader> read_material_shaders(const MaterialTechniqueSet* techset, const buffer_layout& layout, std::set<std::string>& errors)
		{
			std::vector<material_shader> materials;
			std::set<std::uint64_t> added;
			for (std::size_t i = 0; techset->maskedTechniques && i < get_technique_count(techset); i++)
			{
				const auto* technique = techset->maskedTechniques[i];
				const auto slot = get_technique_type(techset, i).value();
				if (!technique || !technique->pixelShader || slot < TECHNIQUE_SLOT_LIT || slot > TECHNIQUE_SLOT_LIT_LAST
					|| !added.emplace(technique->pixelShader->name.value).second)
				{
					continue;
				}

				const auto* shader = technique->pixelShader;
				if (!shader->prog.loadDef.program)
				{
					shader = static_cast<const MaterialPixelShader*>(db_find_asset(ASSET_TYPE_PIXELSHADER, xhash_name(shader->name)));
				}

				if (!shader || !shader->prog.loadDef.program)
				{
					errors.emplace(std::format("pixel shader {} is not loaded", xhash_name(technique->pixelShader->name)));
					continue;
				}

				try
				{
					materials.emplace_back(read_material_shader({shader->prog.loadDef.program, shader->prog.loadDef.programSize}, layout));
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
			const auto material = std::ranges::find_if(materials, [&](const material_shader& entry) { return has_same_fields(entry, lighting); });
			if (material == materials.end())
			{
				throw std::runtime_error("the source has no shader with the surface fields of the donor");
			}

			return *material;
		}

		std::map<std::size_t, std::string> splice_techniques(const std::vector<material_shader>& materials, const donor_techset& donor, slot_route& route)
		{
			material_slots source_slots;
			material_slots lighting_slots;
			for (const auto& lighting : donor.lighting | std::views::values)
			{
				add_slots(source_slots, find_material_shader(materials, lighting).slots);
				add_slots(lighting_slots, lighting.slots);
			}

			route = make_slot_route(source_slots, lighting_slots, donor.other_slots, donor.layout);

			struct splice_job
			{
				const material_shader* material;
				const lighting_shader* lighting;
				std::string program;
			};

			std::vector<splice_job> jobs;
			std::unordered_map<const target::MaterialPixelShader*, std::size_t> shader_to_job;
			std::vector<std::pair<std::size_t, std::size_t>> index_to_job;
			for (const auto& [index, lighting] : donor.lighting)
			{
				const auto* ps = donor.techset->maskedTechniques[index]->pixelShader;
				const auto [it, inserted] = shader_to_job.try_emplace(ps, jobs.size());
				if (inserted)
				{
					jobs.push_back({&find_material_shader(materials, lighting), &lighting, {}});
				}
				index_to_job.emplace_back(index, it->second);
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

		std::optional<native_material> make_native_material(const Material* asset, const MaterialTechniqueSet* techset, const std::string& key)
		{
			std::set<std::string> errors;
			const auto materials = read_material_shaders(techset, read_layout(asset), errors);
			if (materials.empty() && errors.empty())
			{
				return std::nullopt;
			}

			if (!materials.empty())
			{
				for (const auto* donor : find_donors(techset, materials.front(), errors))
				{
					try
					{
						native_material result{};
						const auto programs = splice_techniques(materials, *donor, result.route);
						const auto name = std::format("iw9_jup_{:016x}", hash_value(target::xhash(key).value));
						dump_techset(*donor, name, programs, is_two_sided(techset), has_decal_offset(techset));
						result.techset = hash_value(target::xhash(name).value);
						result.donor = donor->material;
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

			ZONETOOL_WARNING("techset \"%s\": no native JUP shader (%s)", xhash_name(techset->name).data(), reasons.empty() ? "no lighting donor" : reasons.data());
			return std::nullopt;
		}
	}

	std::optional<std::uint64_t> find_additive_techset(const Material* asset, const std::uint64_t donor_techset)
	{
		const auto techset = asset->techniqueSet ? hash_value(asset->techniqueSet->name.value) : 0;
		const auto two_sided = techset == hash_value(xhash("iw8_iw9_world_vertex_add_2s").value);
		if ((!two_sided && techset != hash_value(xhash("iw8_iw9_world_vertex_add").value)) || !library)
		{
			return std::nullopt;
		}

		const auto donor = std::ranges::find_if(library->techsets, [&](const converter::jup::material::donor_techset& entry)
		{
			return hash_value(entry.techset->name.value) == donor_techset;
		});
		if (donor == library->techsets.end())
		{
			ZONETOOL_WARNING("material \"%s\": the JUP donor of the additive techset is missing", xhash_name(asset->name).data());
			return std::nullopt;
		}

		const auto name = std::format("iw9_jup_world_add{}_{:016x}", two_sided ? "_2s" : "", donor_techset);
		if (additive_techsets.emplace(name).second)
		{
			const auto program = dxil::compile_pixel_shader(make_additive_source(donor->layout));
			std::map<std::size_t, std::string> programs;
			for (std::size_t i = 0; i < target::get_technique_count(donor->techset); i++)
			{
				const auto* technique = donor->techset->maskedTechniques[i];
				if (technique && technique->pixelShader)
				{
					programs.emplace(i, program);
				}
			}

			dump_techset(*donor, name, programs, two_sided, false);
		}

		return hash_value(target::xhash(name).value);
	}

	const native_material* find_native_material(const Material* asset, const donor_materials& donors, const std::vector<std::string>& techset_zones)
	{
		const auto* techset = asset->techniqueSet;
		if (!techset)
		{
			return nullptr;
		}

		if (const auto* loaded = static_cast<const MaterialTechniqueSet*>(db_find_asset(ASSET_TYPE_TECHNIQUE_SET, xhash_name(techset->name))))
		{
			techset = loaded;
		}

		auto key = xhash_name(techset->name);
		const auto layout = read_layout(asset);
		for (const auto slot : layout.constants)
		{
			key += std::format("_c{}", slot);
		}

		for (const auto slot : layout.textures)
		{
			key += std::format("_t{}", slot);
		}

		if (is_two_sided(techset))
		{
			key += "_2s";
		}

		if (has_decal_offset(techset))
		{
			key += "_decal";
		}

		const auto [entry, added] = native_materials.try_emplace(key);
		if (added)
		{
			if (!library)
			{
				load_library(donors, techset_zones);
			}

			entry->second = make_native_material(asset, techset, key);
		}

		return entry->second ? &*entry->second : nullptr;
	}

	bool has_decal_offset(const MaterialTechniqueSet* techset)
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

	target::MaterialTechniqueSet* make_decal_techset(const target::MaterialTechniqueSet* donor, const std::string& name, utils::memory::allocator& allocator)
	{
		const auto count = static_cast<std::size_t>(target::get_technique_count(donor));
		auto* techset = copy_array(donor, 1, allocator);
		techset->name.value = hash_value(target::xhash(name).value);
		techset->maskedTechniques = copy_array(donor->maskedTechniques, count, allocator);
		for (std::size_t i = 0; i < count; i++)
		{
			auto*& technique = techset->maskedTechniques[i];
			if (!technique
				|| (technique->stateBits.depthStencilRasterizerBits & target::GFX_RASTERIZER_OFFSET_MASK) == target::GFX_RASTERIZER_OFFSET_SHADOW
				|| (technique->stateBits.blendBits & target::GFX_BLEND_NO_COLOR_WRITE) == target::GFX_BLEND_NO_COLOR_WRITE)
			{
				continue;
			}

			technique = copy_array(technique, 1, allocator);
			technique->name.value = hash_value(target::xhash(std::format("{}_decal_t{}", name, i)).value);
			technique->stateBits.depthStencilRasterizerBits =
				(technique->stateBits.depthStencilRasterizerBits & ~static_cast<std::uint64_t>(target::GFX_RASTERIZER_OFFSET_MASK))
				| target::GFX_RASTERIZER_OFFSET_DECAL;
			const auto states = static_cast<std::size_t>(technique->pipelineStateInputLayoutCount) * technique->renderTargetFormatCount;
			technique->pipelineStates = states ? allocator.allocate_array<target::Packed128>(states) : nullptr;
			for (std::size_t state = 0; state < states; state++)
			{
				technique->pipelineStates[state].p0 = hash_value(target::xhash(std::format("{}_decal_pso_{}_{}", name, i, state)).value);
			}
		}

		return techset;
	}

	void finish_native_materials()
	{
		if (library)
		{
			const auto count = std::ranges::count_if(native_materials, [](const auto& entry) { return entry.second.has_value(); });
			ZONETOOL_INFO("%zu of %zu techsets use native IW9 shaders", static_cast<std::size_t>(count), native_materials.size());
		}

		native_materials.clear();
		additive_techsets.clear();
		library.reset();
	}
}
