#include <std_include.hpp>

#include "../../include.hpp"
#include "native.hpp"
#include "displacement.hpp"
#include "effect.hpp"

#include <iw7/assets/techset.hpp>
#include <iw7/assets/vertexshader.hpp>
#include <iw7/assets/pixelshader.hpp>
#include <utils/cryptography.hpp>
#include <utils/string.hpp>

namespace zonetool::iw6::converter::iw7::techset::native
{
	namespace
	{
		template <typename T>
		T* find_loaded(const XAssetType type, T* asset)
		{
			const auto loaded = asset ? static_cast<T*>(db_find_asset(type, asset->name)) : nullptr;
			return loaded ? loaded : asset;
		}

		template <typename Shader>
		std::shared_ptr<shader_stage> make_stage(const MaterialPass& pass, const Shader* shader, const target::MaterialShaderStageFlags flag)
		{
			if (!shader || !shader->prog.loadDef.program || !shader->prog.loadDef.programSize)
			{
				throw std::runtime_error(utils::string::va("technique has no shader program %s", shader ? shader->name : "none"));
			}

			auto stage = std::make_shared<shader_stage>();
			stage->flag = flag;
			stage->name = shader->name;
			stage->custom_samplers = flag == target::MTL_SHADER_STAGE_PS ? pass.customSamplerFlags : 0;
			stage->program = alys::shader::shader_object::parse(std::string(reinterpret_cast<const char*>(shader->prog.loadDef.program), shader->prog.loadDef.programSize));
			for (auto i = 0; i < pass.perPrimArgCount + pass.perObjArgCount + pass.stableArgCount; i++)
			{
				if (pass.args[i].shader & flag)
				{
					const auto buffer = i < pass.perPrimArgCount ? PER_PRIM_BUFFER : i < pass.perPrimArgCount + pass.perObjArgCount ? PER_OBJECT_BUFFER : STABLE_BUFFER;
					stage->source_args.emplace_back(buffer, pass.args[i]);
				}
			}

			return stage;
		}

		std::shared_ptr<shader_stage> make_vertex_stage(const MaterialPass& pass)
		{
			auto stage = make_stage(pass, find_loaded(ASSET_TYPE_VERTEXSHADER, pass.vertexShader), target::MTL_SHADER_STAGE_VS);
			if (pass.domainShader)
			{
				const auto domain = make_stage(pass, find_loaded(ASSET_TYPE_DOMAINSHADER, pass.domainShader), static_cast<target::MaterialShaderStageFlags>(MTL_ARG_STAGE_DOMAIN));
				flatten_displacement(*stage, *domain);
			}

			return stage;
		}

		bool is_matrix(const std::uint32_t source)
		{
			return source >= target::CONST_SRC_CODE_VIEW_MATRIX;
		}

		constant_buffer get_buffer(const std::uint32_t source)
		{
			switch (source)
			{
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0:
			case target::CONST_SRC_CODE_SH_PROBE_PARAMS:
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0:
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX0:
			case target::CONST_SRC_CODE_INVERSE_WORLD_VIEW_MATRIX0:
			case target::CONST_SRC_CODE_INVERSE_TRANSPOSE_WORLD_VIEW_MATRIX0:
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX1:
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX2:
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX:
				return PER_PRIM_BUFFER;
			case target::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX:
			case target::CONST_SRC_CODE_TRANSPOSE_VIEW_MATRIX:
			case target::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_MATRIX:
			case target::CONST_SRC_CODE_TRANSPOSE_PROJECTION_MATRIX:
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX0:
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX1:
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX2:
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR0:
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR1:
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR2:
				return PER_OBJECT_BUFFER;
			default:
				return STABLE_BUFFER;
			}
		}

		std::optional<std::uint32_t> get_stock_row(const std::uint32_t source)
		{
			switch (source)
			{
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_MATRIX0:
			case target::CONST_SRC_CODE_TRANSPOSE_VIEW_PROJECTION_MATRIX:
				return 0;
			case target::CONST_SRC_CODE_TRANSPOSE_PROJECTION_MATRIX:
				return 2;
			case target::CONST_SRC_CODE_SH_PROBE_PARAMS:
				return 5;
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX0:
				return 6;
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_PROJECTION_MATRIX0:
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX0:
			case target::CONST_SRC_CODE_INVERSE_TRANSPOSE_VIEW_MATRIX:
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR0:
				return 7;
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR1:
				return 8;
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_SPARK_COLOR2:
				return 9;
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX1:
				return 10;
			case target::CONST_SRC_CODE_PARTICLE_CLOUD_MATRIX2:
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX1:
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_OUTDOOR_LOOKUP_MATRIX:
				return 11;
			case target::CONST_SRC_CODE_TRANSPOSE_WORLD_VIEW_MATRIX2:
				return 15;
			default:
				return {};
			}
		}

		void check_row(const shader_stage& stage, const std::uint32_t buffer, const std::uint32_t row)
		{
			if (buffer == STABLE_BUFFER && row >= CODE_ROW_BASE)
			{
				return;
			}

			for (const auto& [arg_buffer, arg] : stage.source_args)
			{
				if (arg_buffer == buffer && arg.type == MTL_ARG_CODE_CONST && row >= arg.dest && row < arg.dest + std::max(1u, static_cast<std::uint32_t>(arg.u.codeConst.rowCount)))
				{
					throw std::runtime_error(utils::string::va("code constant %u has no IW7 value", arg.u.codeConst.index));
				}
			}

			throw std::runtime_error(utils::string::va("cb%u[%u] of \"%s\" has no source", buffer, row, stage.name.data()));
		}

		packed_constants pack_constants(const native_pass& pass)
		{
			std::set<std::uint32_t> sources;
			for (const auto& stage : {pass.vertex, pass.pixel})
			{
				if (!stage)
				{
					continue;
				}

				for (const auto& [buffer, rows] : collect_usage(stage->instructions()).rows)
				{
					for (const auto row : rows)
					{
						if (buffer != MATERIAL_BUFFER)
						{
							check_row(*stage, buffer, row);
							sources.emplace((row - CODE_ROW_BASE) / 4);
						}
					}
				}
			}

			packed_constants packed{};
			std::array<std::set<std::uint32_t>, 3> used;
			const auto place = [&](const std::uint32_t source, const std::uint32_t row)
			{
				const auto buffer = get_buffer(source);
				const auto rows = std::views::iota(row, row + (is_matrix(source) ? 4 : 1));
				if (std::ranges::any_of(rows, [&](const std::uint32_t value) { return used[buffer].contains(value); }))
				{
					return false;
				}

				used[buffer].insert(rows.begin(), rows.end());
				packed.rows.emplace(source, constant_row{buffer, row});
				packed.sizes[buffer] = *used[buffer].rbegin() + 1;
				return true;
			};

			std::erase_if(sources, [&](const std::uint32_t source)
			{
				const auto row = get_stock_row(source);
				return row && place(source, *row);
			});

			for (const auto source : sources)
			{
				place(source, packed.sizes[get_buffer(source)]);
			}

			return packed;
		}

		target::MaterialShaderArgument make_arg(const target::MaterialShaderArgumentType type, const target::MaterialShaderStageFlags stage, const std::uint32_t dest)
		{
			target::MaterialShaderArgument arg{};
			arg.type = type;
			arg.shader = static_cast<unsigned char>(stage);
			arg.dest = static_cast<unsigned short>(dest);
			return arg;
		}

		void add_constant_args(shader_stage& stage, const packed_constants& packed, std::array<std::vector<target::MaterialShaderArgument>, 3>& args)
		{
			auto& instructions = stage.instructions();
			const auto usage = collect_usage(instructions);
			const auto rows = usage.rows.find(STABLE_BUFFER);
			if (rows == usage.rows.end())
			{
				return;
			}

			std::set<std::uint32_t> sources;
			for (const auto row : rows->second)
			{
				const auto source = (row - CODE_ROW_BASE) / 4;
				const auto& first = packed.rows.at(source);
				replace_constant(instructions, {STABLE_BUFFER, row}, constant_row{first.buffer, first.row + (row - CODE_ROW_BASE) % 4});
				sources.emplace(source);
			}

			for (const auto source : sources)
			{
				const auto& first = packed.rows.at(source);
				auto arg = make_arg(target::MTL_ARG_CODE_CONST, stage.flag, first.row);
				arg.u.codeConst.index = static_cast<unsigned short>(source);
				arg.u.codeConst.rowCount = is_matrix(source) ? 4 : 1;
				args[first.buffer].emplace_back(arg);
			}
		}

		std::uint32_t find_name_hash(const shader_stage& stage, const std::uint8_t type, const std::uint32_t dest)
		{
			const auto entry = std::ranges::find_if(stage.source_args, [&](const source_arg& value)
			{
				return value.arg.type == type && value.arg.dest == dest;
			});

			if (entry == stage.source_args.end())
			{
				throw std::runtime_error(utils::string::va("slot %u of \"%s\" has no source", dest, stage.name.data()));
			}

			return entry->arg.u.nameHash;
		}

		bool uses_lightmap(shader_stage& stage)
		{
			const auto textures = collect_usage(stage.instructions()).textures;
			return textures.contains(IW7_SLOT_LIGHTMAP_PRIMARY) || textures.contains(IW7_SLOT_LIGHTMAP_SECONDARY);
		}

		void add_resource_args(shader_stage& stage, const bool lightmapped, std::vector<target::MaterialShaderArgument>& args)
		{
			auto& instructions = stage.instructions();
			const auto usage = collect_usage(instructions);
			std::set<std::uint32_t> used;
			std::ranges::copy_if(usage.textures, std::inserter(used, used.end()), [](const std::uint32_t slot) { return slot < LOCAL_SLOT_BASE; });
			for (auto slot = static_cast<std::uint32_t>(IW7_SLOT_MODEL_PROBES); slot <= IW7_SLOT_LIGHT_Z_BINS; slot++) // the engine binds these
			{
				used.emplace(slot);
			}

			std::set<std::uint32_t> used_samplers;
			for (const auto slot : {IW7_SLOT_LIGHTMAP_PRIMARY, IW7_SLOT_LIGHTMAP_SECONDARY, IW7_SLOT_LIGHTMAP_SECONDARY_UNORM})
			{
				if (lightmapped) // sub_140DE5550
				{
					used.emplace(slot);
					used_samplers.emplace(slot);
				}
			}

			std::map<std::uint32_t, std::uint32_t> textures;
			auto next_texture = 0u;
			for (const auto slot : usage.textures)
			{
				if (slot < LOCAL_SLOT_BASE)
				{
					if (slot < IW7_SLOT_MODEL_PROBES && slot != IW7_SLOT_LIGHTMAP_PRIMARY && slot != IW7_SLOT_LIGHTMAP_SECONDARY)
					{
						throw std::runtime_error(utils::string::va("texture t%u of \"%s\" has no source", slot, stage.name.data()));
					}

					continue;
				}

				while (!used.emplace(next_texture).second)
				{
					next_texture++;
				}

				textures.emplace(slot, next_texture);
				const auto is_code = slot >= CODE_SLOT_BASE;
				auto arg = make_arg(is_code ? target::MTL_ARG_CODE_TEXTURE : target::MTL_ARG_MATERIAL_TEXTURE, stage.flag, next_texture);
				arg.u.nameHash = is_code ? slot - CODE_SLOT_BASE : find_name_hash(stage, MTL_ARG_MATERIAL_TEXTURE, slot - LOCAL_SLOT_BASE);
				args.emplace_back(arg);
			}

			std::map<std::uint32_t, std::uint32_t> samplers;
			auto next_sampler = 0u;
			for (const auto sampler : usage.samplers)
			{
				if (sampler < MATERIAL_SAMPLER_BASE)
				{
					throw std::runtime_error(utils::string::va("sampler s%u of \"%s\" has no source", sampler, stage.name.data()));
				}

				while (!used_samplers.emplace(next_sampler).second)
				{
					next_sampler++;
				}

				samplers.emplace(sampler, next_sampler);
				const auto is_code = sampler >= CODE_SAMPLER_BASE;
				auto arg = make_arg(is_code ? target::MTL_ARG_CODE_SAMPLER : target::MTL_ARG_MATERIAL_SAMPLER, stage.flag, next_sampler);
				arg.u.nameHash = is_code ? sampler - CODE_SAMPLER_BASE : find_name_hash(stage, MTL_ARG_MATERIAL_SAMPLER, sampler - MATERIAL_SAMPLER_BASE);
				args.emplace_back(arg);
			}

			if (next_sampler >= D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT)
			{
				throw std::runtime_error("shader needs more than 16 samplers");
			}

			relocate_slots(instructions, D3D10_SB_OPERAND_TYPE_RESOURCE, textures);
			relocate_slots(instructions, D3D10_SB_OPERAND_TYPE_SAMPLER, samplers);
		}

		bool add_material_constants(shader_stage& stage, std::vector<target::MaterialShaderArgument>& args)
		{
			const auto usage = collect_usage(stage.instructions());
			if (!usage.rows.contains(MATERIAL_BUFFER) && !usage.whole_buffers.contains(MATERIAL_BUFFER))
			{
				return false;
			}

			for (const auto& [buffer, source] : stage.source_args)
			{
				if (source.type == MTL_ARG_MATERIAL_CONST)
				{
					auto arg = make_arg(target::MTL_ARG_MATERIAL_CONST, stage.flag, source.dest);
					arg.u.nameHash = source.u.nameHash;
					args.emplace_back(arg);
				}
			}

			return true;
		}

		std::string hash_program(const std::string& program)
		{
			return utils::cryptography::sha1::compute(program, true).substr(0, 16);
		}

		template <typename Shader>
		Shader* make_shader(shader_stage& stage, utils::memory::allocator& allocator)
		{
			remove_unused_declarations(stage.instructions());
			const auto program = stage.program.serialize();
			check_program(program, stage.name);

			auto* shader = allocator.allocate<Shader>();
			shader->name = allocator.duplicate_string(hash_program(program));
			shader->debugName = shader->name;
			shader->prog.loadDef.program = allocator.allocate_array<unsigned char>(program.size());
			std::memcpy(shader->prog.loadDef.program, program.data(), program.size());
			shader->prog.loadDef.programSize = static_cast<unsigned int>(program.size());
			return shader;
		}

		std::uint64_t get_buffer_flags(shader_stage& vertex, const packed_constants& packed, const bool uses_material)
		{
			std::uint64_t flags = uses_material ? target::PASS_RESOURCE_MATERIAL_BUFFER : 0;
			flags |= packed.sizes[PER_PRIM_BUFFER] ? target::PASS_RESOURCE_PER_PRIM_BUFFER : 0;
			flags |= packed.sizes[PER_OBJECT_BUFFER] ? target::PASS_RESOURCE_PER_OBJECT_BUFFER : 0;
			flags |= packed.sizes[STABLE_BUFFER] ? target::PASS_RESOURCE_STABLE_BUFFER : 0;
			const auto buffers = collect_usage(vertex.instructions()).whole_buffers;
			flags |= buffers.contains(INSTANCE_BUFFER) ? target::PASS_RESOURCE_INSTANCED : 0;
			flags |= buffers.contains(INSTANCE_LIGHTING_BUFFER) ? target::PASS_RESOURCE_INSTANCED_LIGHTING : 0;
			return flags;
		}

		std::uint64_t get_texture_flags(const std::set<std::uint32_t>& textures)
		{
			std::uint64_t flags{};
			for (const auto& [slot, flag] : std::initializer_list<std::pair<std::uint32_t, std::uint64_t>>{
				{IW7_SLOT_MODEL_PROBES, target::PASS_RESOURCE_MODEL_PROBES},
				{IW7_SLOT_LIGHTS, target::PASS_RESOURCE_LIGHTS},
				{IW7_SLOT_SPOT_SHADOWS, target::PASS_RESOURCE_LIGHTS},
				{IW7_SLOT_REFLECTION_PROBES, target::PASS_RESOURCE_REFLECTION_PROBES},
				{IW7_SLOT_EFFECT_QUADS, target::PASS_RESOURCE_EFFECT_QUADS},
				{IW7_SLOT_LIGHT_TILES, target::PASS_RESOURCE_LIGHT_TILES},
				{IW7_SLOT_LIGHT_Z_BINS, target::PASS_RESOURCE_LIGHT_Z_BINS}})
			{
				flags |= textures.contains(slot) ? flag : 0;
			}

			return flags;
		}

		bool has_optional_streams(const native_pass& pass)
		{
			return pass.vertex_decl && pass.vertex_decl->hasOptionalSource;
		}

		target::MaterialPassVertexFormat get_pass_vertex_format(const native_techset& techset, const native_pass& pass)
		{
			if (techset.geometry == surface_geometry::effect_cloud || is_distortion(pass.source))
			{
				return target::PASS_VERTEX_FORMAT_WORLD;
			}

			if (techset.geometry == surface_geometry::effect_quad)
			{
				return target::PASS_VERTEX_FORMAT_EFFECT_QUAD;
			}

			if (pass.role != pass_role::lit)
			{
				const auto world_layers = techset.geometry == surface_geometry::world && has_optional_streams(pass);
				return world_layers ? target::PASS_VERTEX_FORMAT_WORLD : target::PASS_VERTEX_FORMAT_MODEL;
			}

			switch (techset.geometry)
			{
			case surface_geometry::model:
				return target::PASS_VERTEX_FORMAT_MODEL_LIT;
			case surface_geometry::vertex_lit_model:
				return target::PASS_VERTEX_FORMAT_MODEL_VERTLIT;
			default:
				return target::PASS_VERTEX_FORMAT_WORLD;
			}
		}

		std::uint16_t get_technique_flags(const native_pass& pass)
		{
			if (has_optional_streams(pass))
			{
				return target::TECHNIQUE_FLAG_OPTIONAL_STREAMS;
			}

			const auto position_only = pass.vertex_decl && pass.vertex_decl->streamCount == 1;
			return pass.role == pass_role::prepass && !pass.pixel && !pass.instanced && position_only ? target::TECHNIQUE_FLAG_POSITION_ONLY_PREPASS : 0;
		}

		target::MaterialTechnique* make_technique(const native_techset& techset, const native_pass& pass, utils::memory::allocator& allocator)
		{
			const auto packed = pack_constants(pass);
			if (pass.instanced && packed.sizes[PER_PRIM_BUFFER])
			{
				throw std::runtime_error("instanced shader reads a constant of the model");
			}

			std::array<std::vector<target::MaterialShaderArgument>, 3> args;
			std::vector<target::MaterialShaderArgument> resources;
			auto uses_material = false;
			const auto lightmapped = pass.pixel && uses_lightmap(*pass.pixel);
			for (const auto& stage : {pass.vertex, pass.pixel})
			{
				if (stage)
				{
					add_constant_args(*stage, packed, args);
					uses_material |= add_material_constants(*stage, resources);
					add_resource_args(*stage, lightmapped && stage == pass.pixel, resources);
				}
			}

			args[2].insert(args[2].end(), resources.begin(), resources.end());
			std::vector<target::MaterialShaderArgument> list;
			for (auto& group : args)
			{
				std::ranges::stable_sort(group, {}, [](const target::MaterialShaderArgument& arg)
				{
					const auto named = arg.type == target::MTL_ARG_MATERIAL_CONST || arg.type == target::MTL_ARG_MATERIAL_TEXTURE || arg.type == target::MTL_ARG_MATERIAL_SAMPLER;
					return std::tuple(arg.type, named ? arg.u.nameHash : arg.dest, arg.dest);
				});

				list.insert(list.end(), group.begin(), group.end());
			}

			auto* technique = reinterpret_cast<target::MaterialTechnique*>(allocator.allocate_array<char>(sizeof(target::MaterialTechnique)));
			technique->hdr.passCount = 1;

			auto& result = technique->passArray[0];
			result.vertexShader = make_shader<target::MaterialVertexShader>(*pass.vertex, allocator);
			result.vertexDecl = pass.vertex_decl;
			result.resourceFlags = get_buffer_flags(*pass.vertex, packed, uses_material) | get_texture_flags(collect_usage(pass.vertex->instructions()).textures);
			result.pixelOutputMask = pass.pixel ? techset.variant.output == pixel_output::premultiplied ? 3 : 1 : 0;
			if (pass.pixel)
			{
				check_linkage(pass.vertex->program, pass.pixel->program, pass.pixel->name);
				result.pixelShader = make_shader<target::MaterialPixelShader>(*pass.pixel, allocator);
				result.resourceFlags |= get_texture_flags(collect_usage(pass.pixel->instructions()).textures);
				result.codeSamplerMask = lightmapped ? 7 : 0;
			}
			else
			{
				result.pixelShader = allocator.allocate<target::MaterialPixelShader>();
				result.pixelShader->name = allocator.duplicate_string("null.hlsl");
			}

			result.perPrimArgCount = static_cast<unsigned char>(args[0].size());
			result.perObjArgCount = static_cast<unsigned char>(args[1].size());
			result.stableArgCount = static_cast<unsigned char>(args[2].size());
			result.perPrimArgSize = static_cast<unsigned short>(packed.sizes[PER_PRIM_BUFFER] * 16);
			result.perObjArgSize = static_cast<unsigned short>(packed.sizes[PER_OBJECT_BUFFER] * 16);
			result.stableArgSize = static_cast<unsigned short>(packed.sizes[STABLE_BUFFER] * 16);
			result.customBufferFlags = pass.role == pass_role::shadow ? 3 : 1;
			result.depthStencilStateMask = pass.role == pass_role::prepass ? 0x17 : 1;
			result.customSamplerFlags = 1;
			result.vertexFormat = get_pass_vertex_format(techset, pass);
			technique->hdr.flags = get_technique_flags(pass);
			result.args = allocator.allocate_array<target::MaterialShaderArgument>(list.size());
			std::ranges::copy(list, result.args);

			const auto role = std::array{"prepass", "shadow", "sky", "unlit", "lit"}[static_cast<std::size_t>(pass.role)];
			technique->hdr.name = allocator.duplicate_string(std::format("iw6_{}_{}_{}", role, result.vertexShader->name,
				hash_program(result.pixelShader->name + (pass.pixel ? techset.name : std::string(pass.vertex_decl->name)))));
			return technique;
		}

		void dump_techset(const native_techset& techset)
		{
			utils::memory::allocator allocator;
			std::vector<target::MaterialTechnique*> techniques;
			for (const auto& pass : techset.passes)
			{
				techniques.emplace_back(make_technique(techset, pass, allocator));
			}

			for (auto i = 0u; i < techniques.size(); i++)
			{
				target::vertex_shader::dump(techniques[i]->passArray[0].vertexShader);
				if (techset.passes[i].pixel)
				{
					target::pixel_shader::dump(techniques[i]->passArray[0].pixelShader);
				}
			}

			auto* asset = allocator.allocate<target::MaterialTechniqueSet>();
			asset->name = allocator.duplicate_string(techset.name);
			asset->worldVertFormat = techset.vertex_format;

			std::vector<target::MaterialTechnique*> masked;
			for (const auto& [slot, pass] : techset.slots)
			{
				asset->techniqueMask[slot >> 6] |= 1ull << (slot & target::TECHNIQUE_MASK);
				masked.emplace_back(techniques[pass]);
			}

			for (auto i = 1u; i < std::size(asset->techniqueMaskStartIndex); i++)
			{
				asset->techniqueMaskStartIndex[i] = static_cast<short>(asset->techniqueMaskStartIndex[i - 1] + std::popcount(asset->techniqueMask[i - 1]));
			}

			asset->techniqueCount = static_cast<unsigned short>(masked.size());
			asset->techniques = masked.data();
			target::techset::dump(asset);
		}

		std::uint8_t get_rasterizer_state(const state_definition& state)
		{
			return static_cast<std::uint8_t>((state.load_bits[0] >> 3 & 3) | (state.load_bits[1] >> 4 & 3) << 2);
		}

		std::array<std::uint64_t, 14> make_depth_stencil_states(const std::uint32_t bits) // 284692 states of stock materials
		{
			const auto combine = [](const std::uint64_t high, const std::uint32_t low) { return high << 32 | low; };
			const auto depth = bits & 0xCF;
			return
			{
				combine(0x1111, bits & ~0x30u),
				combine(0x7676, 0xE02E0240 | depth),
				combine(0x5656, 0xE02E0240 | depth),
				combine(0x1010, 0xE02E0240 | depth),
				combine(0x0404, 0xE02E0240 | depth),
				combine(0x1111, (bits & ~0x3Eu) | 0xC),
				combine(0x0808, (bits & ~0x3Eu) | 0xC),
				combine(0x0808, 0x00040040 | depth),
				combine(0x0808, 0x0004004C | (bits & 0xC1)),
				combine(0x8080, bits & ~0x30u),
				combine(0x1111, (bits & ~0x30u) | 1),
				combine(0x7676, 0xE02E0241 | depth),
				combine(0x5656, 0xE02E0241 | depth),
				combine(0x1010, 0xE02E0241 | depth),
			};
		}

		struct technique_source
		{
			std::uint32_t type;
			const MaterialTechnique* technique;
		};

		std::optional<technique_source> find_technique(const MaterialTechniqueSet* techset, const std::uint32_t type)
		{
			const auto* technique = techset->techniques[type];
			if (!technique)
			{
				return {};
			}

			const auto flat = type + TECHNIQUE_NO_DISPLACEMENT_DEPTH_PREPASS;
			if (technique->passArray[0].hullShader && techset->techniques[flat])
			{
				return technique_source{flat, techset->techniques[flat]};
			}

			return technique_source{type, technique};
		}

		std::optional<technique_source> find_shaded_technique(const MaterialTechniqueSet* techset)
		{
			for (const auto type : {TECHNIQUE_LIT_DIR, TECHNIQUE_LIT, TECHNIQUE_UNLIT, TECHNIQUE_EMISSIVE})
			{
				if (const auto technique = find_technique(techset, type))
				{
					return technique;
				}
			}

			return {};
		}

		pixel_output get_effect_output(const MaterialTechniqueSet* techset, const blend_kind blend, const std::uint32_t source)
		{
			if (is_distortion(techset->techniques[TECHNIQUE_EMISSIVE]))
			{
				return pixel_output::scene;
			}

			switch (blend)
			{
			case blend_kind::replace:
			case blend_kind::premultiplied:
				return pixel_output::premultiplied;
			case blend_kind::additive:
				return source == GFXS_BLEND_ONE ? pixel_output::additive
					: source == GFXS_BLEND_SRCALPHA || source == GFXS_BLEND_SRC1ALPHA ? pixel_output::additive_by_alpha : pixel_output::scene;
			default:
				return pixel_output::scene;
			}
		}

		surface_variant get_variant(const Material* asset, const MaterialTechniqueSet* techset, const surface_geometry geometry, const GfxStateBits& state)
		{
			const auto bits = state.loadBits[2];
			if (asset->cameraRegion == CAMERA_REGION_NONE || !(bits & GFXS_BLENDOP_RGB_MASK))
			{
				return {blend_kind::replace, pixel_output::scene, true, false, asset->cameraRegion == CAMERA_REGION_NONE, asset->info.sortKey == 2}; // sky
			}

			const auto source = bits & 0xF;
			const auto destination = bits >> 4 & 0xF;
			const auto is_dual = [](const std::uint32_t factor) { return factor >= GFXS_BLEND_SRC1COLOR; };
			surface_variant variant{};
			variant.dual_source = is_dual(source) || is_dual(destination);
			if (source == GFXS_BLEND_DESTCOLOR && destination == GFXS_BLEND_SRCCOLOR)
			{
				variant.blend = blend_kind::multiply_double;
			}
			else if (source == GFXS_BLEND_ZERO || (source == GFXS_BLEND_DESTCOLOR && destination == GFXS_BLEND_ZERO))
			{
				variant.blend = blend_kind::multiply;
			}
			else if (destination == GFXS_BLEND_ONE && asset->cameraRegion != CAMERA_REGION_LIT_OPAQUE)
			{
				variant.blend = blend_kind::additive;
			}
			else if (source == GFXS_BLEND_ONE)
			{
				variant.blend = blend_kind::premultiplied;
			}

			variant.output = is_effect(geometry) ? get_effect_output(techset, variant.blend, source) : pixel_output::scene;
			variant.post_fog = asset->cameraRegion == CAMERA_REGION_LIT_OPAQUE || asset->cameraRegion == CAMERA_REGION_LIT_DECAL;
			return variant;
		}

		std::string get_variant_suffix(const surface_variant& variant)
		{
			if (variant.opaque)
			{
				return variant.hidden ? "_hidden" : "";
			}

			switch (variant.output)
			{
			case pixel_output::premultiplied:
				return variant.blend == blend_kind::premultiplied ? "_premultiplied" : "";
			case pixel_output::additive:
				return "_add";
			case pixel_output::additive_by_alpha:
				return "_addalpha";
			default:
				break;
			}

			return std::string(std::array{"_blend", "_premultiplied", "_add", "_multiply", "_multiply2"}[static_cast<std::size_t>(variant.blend)])
				+ (variant.dual_source ? "_src1" : "");
		}

		std::string_view get_geometry_prefix(const surface_geometry geometry)
		{
			switch (geometry)
			{
			case surface_geometry::effect_quad:
				return "eq_";
			case surface_geometry::effect_mesh:
				return "el_";
			case surface_geometry::effect_trail:
				return "ev_";
			default:
				return "";
			}
		}

		bool reads_code_constant(const MaterialPass& pass, const std::uint32_t source)
		{
			return std::ranges::any_of(std::span(pass.args, pass.perPrimArgCount + pass.perObjArgCount + pass.stableArgCount), [&](const MaterialShaderArgument& arg)
			{
				return arg.type == MTL_ARG_CODE_CONST && arg.u.codeConst.index == source;
			});
		}

		bool has_fog_pass(const MaterialTechnique* technique, const blend_kind blend)
		{
			return technique->hdr.passCount == 2 && blend == blend_kind::multiply && reads_code_constant(technique->passArray[1], CONST_SRC_CODE_FOG)
				&& reads_code_constant(technique->passArray[1], CONST_SRC_CODE_FOG_COLOR_LINEAR);
		}

		pass_role get_shaded_role(const MaterialPass& pass, const bool is_sky)
		{
			if (is_sky || reads_code_constant(pass, CONST_SRC_CODE_FOG_HEIGHT))
			{
				return pass_role::sky;
			}

			return reads_code_constant(pass, CONST_SRC_CODE_LIGHT_DIFFUSE) || pass.customSamplerFlags & (CUSTOM_SAMPLER_LIGHTMAP_PRIMARY | CUSTOM_SAMPLER_LIGHTMAP_SECONDARY) ? pass_role::lit : pass_role::unlit;
		}

		std::optional<surface_geometry> get_geometry(const std::uint32_t material_type)
		{
			switch (material_type)
			{
			case MTL_TYPE_MODEL:
			case MTL_TYPE_MODEL_VERTCOL:
			case MTL_TYPE_MODEL_SUBDIV:
			case MTL_TYPE_MODEL_SUBDIV_VERTCOL:
				return surface_geometry::model;
			case MTL_TYPE_MODEL_VERTLIT:
			case MTL_TYPE_MODEL_VERTLIT_VERTCOL:
			case MTL_TYPE_MODEL_SUBDIV_VERTLIT:
			case MTL_TYPE_MODEL_SUBDIV_VERTLIT_VERTCOL:
				return surface_geometry::vertex_lit_model;
			case MTL_TYPE_WORLD:
			case MTL_TYPE_WORLD_VERTCOL:
				return surface_geometry::world;
			default:
				return {};
			}
		}

		vertex_source get_vertex_source(const surface_geometry geometry)
		{
			switch (geometry)
			{
			case surface_geometry::effect_quad:
				return vertex_source::effect_quads;
			case surface_geometry::effect_mesh:
			case surface_geometry::effect_trail:
				return vertex_source::effect_mesh;
			default:
				return vertex_source::streams;
			}
		}

		native_pass convert_pass(const technique_source& source, const pass_role role, const surface_geometry geometry, const surface_variant& variant, const bool instanced, utils::memory::allocator& allocator)
		{
			const auto& technique = source.technique->passArray[0];
			const auto fog_pass = has_fog_pass(source.technique, variant.blend);
			if (source.technique->hdr.passCount != 1 && !fog_pass)
			{
				throw std::runtime_error("technique has more than one pass");
			}

			native_pass pass{role, instanced, source.type, source.technique};
			pass.vertex = make_vertex_stage(technique);
			if (geometry != surface_geometry::effect_quad)
			{
				pass.vertex_decl = convert_vertex_decl(find_loaded(ASSET_TYPE_VERTEXDECL, technique.vertexDecl), allocator);
			}

			const auto shaded = is_shaded(role);
			const auto fogged = role != pass_role::unlit || variant.opaque || variant.post_fog || fog_pass || reads_code_constant(technique, CONST_SRC_CODE_FOG);
			const auto is_model = geometry == surface_geometry::model || geometry == surface_geometry::vertex_lit_model;
			const auto has_position = role >= pass_role::unlit && (fogged || !is_effect(geometry));
			const auto scene_light = variant.scene_lit ? std::optional(add_scene_light(*pass.vertex)) : std::nullopt;
			const auto outputs = convert_vertex(*pass.vertex, {has_position, is_model, instanced, get_vertex_source(geometry)});
			auto* pixel_shader = find_loaded(ASSET_TYPE_PIXELSHADER, technique.pixelShader);
			if ((!shaded || variant.hidden) && (!pixel_shader || !pixel_shader->prog.loadDef.program))
			{
				return pass;
			}

			pass.pixel = make_stage(technique, pixel_shader, target::MTL_SHADER_STAGE_PS);
			if (scene_light)
			{
				convert_scene_light(*pass.pixel, *scene_light);
			}

			if (shaded)
			{
				const auto screen_input = find_screen_position(*pass.vertex, alys::shader::chunk_osgn).register_;
				convert_pixel(*pass.pixel, {outputs, screen_input, variant.blend, variant.output, variant.opaque, variant.dual_source, role == pass_role::sky, fogged});
			}
			else if (has_discard(*pass.pixel))
			{
				convert_alpha_test(*pass.pixel);
			}
			else
			{
				pass.pixel.reset();
			}

			return pass;
		}

		native_pass make_depth_pass(const technique_source& source, const bool instanced, utils::memory::allocator& allocator)
		{
			const auto& technique = source.technique->passArray[0];
			native_pass pass{pass_role::prepass, instanced, source.type, source.technique};
			pass.from_shaded = true;
			pass.vertex = make_vertex_stage(technique);
			pass.pixel = make_stage(technique, find_loaded(ASSET_TYPE_PIXELSHADER, technique.pixelShader), target::MTL_SHADER_STAGE_PS);
			keep_alpha_test(*pass.pixel);
			if (has_discard(*pass.pixel))
			{
				convert_alpha_test(*pass.pixel);
			}
			else
			{
				pass.pixel.reset();
			}

			remove_unread_outputs(*pass.vertex, pass.pixel.get());
			pass.vertex_decl = convert_vertex_decl(find_loaded(ASSET_TYPE_VERTEXDECL, technique.vertexDecl), allocator, pass.vertex.get());
			convert_vertex(*pass.vertex, {false, true, instanced, vertex_source::streams});
			return pass;
		}

		void add_slots(native_techset& techset, const std::uint32_t pass, const std::uint32_t first, const std::uint32_t count)
		{
			for (auto i = first; i < first + count; i++)
			{
				techset.slots.emplace(i, pass);
				if (techset.geometry == surface_geometry::world)
				{
					techset.slots.emplace(i + target::TECHNIQUE_NO_DISPLACEMENT_DEPTH_PREPASS, pass);
				}
			}
		}

		void add_role_slots(native_techset& techset, const std::uint32_t pass, const bool hidden)
		{
			const auto instanced = techset.passes[pass].instanced;
			const auto base = instanced ? static_cast<std::uint32_t>(target::TECHNIQUE_INSTANCED_DEPTH_PREPASS) : 0u;
			switch (techset.passes[pass].role)
			{
			case pass_role::prepass:
				add_slots(techset, pass, base + target::TECHNIQUE_DEPTH_PREPASS, instanced ? 1 : 6);
				add_slots(techset, pass, base + target::TECHNIQUE_DEPTH_PREPASS_OBJECTID, 1);
				break;
			case pass_role::shadow:
				add_slots(techset, pass, base + target::TECHNIQUE_BUILD_SHADOWMAP_DEPTH, 1);
				break;
			default:
				add_slots(techset, pass, base + target::TECHNIQUE_UNLIT, 1);
				if (hidden)
				{
					break;
				}

				add_slots(techset, pass, base + target::TECHNIQUE_LIT, 14);
				if (techset.passes[pass].role == pass_role::unlit)
				{
					add_slots(techset, pass, base + target::TECHNIQUE_EMISSIVE, 1);
				}
				break;
			}
		}

		void add_effect_passes(native_techset& techset, const MaterialTechniqueSet* source, utils::memory::allocator& allocator)
		{
			for (const auto& [type, slot] : {std::pair{TECHNIQUE_UNLIT, target::TECHNIQUE_UNLIT}, std::pair{TECHNIQUE_EMISSIVE, target::TECHNIQUE_EMISSIVE}})
			{
				const auto technique = find_technique(source, type);
				if (!technique)
				{
					continue;
				}

				const auto pass = static_cast<std::uint32_t>(techset.passes.size());
				techset.passes.emplace_back(convert_pass(*technique, pass_role::unlit, techset.geometry, techset.variant, false, allocator));
				add_slots(techset, pass, slot, 1);
				if (is_distortion(technique->technique))
				{
					add_slots(techset, pass, target::TECHNIQUE_LIT, 14);
				}
			}
		}

		native_techset convert_techset(const MaterialTechniqueSet* source, const surface_geometry geometry, const surface_variant& variant, utils::memory::allocator& allocator)
		{
			native_techset techset{};
			techset.name = std::format("iw6_{}{}{}{}{}", get_geometry_prefix(geometry), utils::string::replace(source->name, "/", "_"), get_variant_suffix(variant), variant.post_fog ? "_fog" : "", variant.scene_lit ? "_lit" : "");
			techset.geometry = geometry;
			techset.variant = variant;
			techset.vertex_format = source->worldVertFormat;
			const auto add_passes = [&](const auto& make_pass)
			{
				for (const auto instanced : {false, true})
				{
					if (!instanced || geometry == surface_geometry::model)
					{
						techset.passes.emplace_back(make_pass(instanced));
						add_role_slots(techset, static_cast<std::uint32_t>(techset.passes.size() - 1), variant.hidden);
					}
				}
			};

			const auto add_technique = [&](const technique_source& technique, const pass_role role)
			{
				add_passes([&](const bool instanced) { return convert_pass(technique, role, geometry, variant, instanced, allocator); });
			};

			const auto shaded = find_shaded_technique(source);
			const auto role = shaded ? get_shaded_role(shaded->technique->passArray[0], variant.sky) : pass_role::unlit;
			if (is_effect(geometry))
			{
				add_effect_passes(techset, source, allocator);
			}
			else if (shaded)
			{
				add_technique(*shaded, role);
			}

			if (const auto prepass = find_technique(source, TECHNIQUE_DEPTH_PREPASS); prepass && !variant.hidden && !is_effect(geometry))
			{
				add_technique(*prepass, pass_role::prepass);
			}
			else if (shaded && role == pass_role::lit && variant.opaque && !variant.hidden && !is_effect(geometry)) // the sun shadow mask reads the depth
			{
				add_passes([&](const bool instanced) { return make_depth_pass(*shaded, instanced, allocator); });
			}

			if (const auto shadow = find_technique(source, TECHNIQUE_BUILD_SHADOWMAP_DEPTH); shadow && !is_effect(geometry))
			{
				add_technique(*shadow, pass_role::shadow);
			}

			if (techset.passes.empty())
			{
				throw std::runtime_error("techset has no technique");
			}

			dump_techset(techset);
			return techset;
		}

		const GfxStateBits& get_state(const Material* asset, const native_pass& pass)
		{
			const auto index = asset->stateBitsEntry[pass.source_type];
			if (index >= asset->stateBitsCount)
			{
				throw std::runtime_error(utils::string::va("material has no state for technique %u", pass.source_type));
			}

			return asset->stateBitsTable[index];
		}
	}

	bool is_shaded(const pass_role role)
	{
		return role >= pass_role::sky;
	}

	bool is_effect(const surface_geometry geometry)
	{
		return geometry >= surface_geometry::effect_quad;
	}

	bool is_distortion(const MaterialTechnique* technique)
	{
		if (!technique)
		{
			return false;
		}

		const auto& pass = technique->passArray[0];
		return std::ranges::any_of(std::span(pass.args, pass.perPrimArgCount + pass.perObjArgCount + pass.stableArgCount), [](const MaterialShaderArgument& arg)
		{
			return arg.type == MTL_ARG_CODE_TEXTURE && arg.u.codeSampler == TEXTURE_SRC_CODE_RESOLVED_POST_SUN;
		});
	}

	const GfxStateBits* get_shaded_state(const Material* asset)
	{
		const auto* techset = find_loaded(ASSET_TYPE_TECHNIQUE_SET, asset->techniqueSet);
		const auto technique = techset ? find_shaded_technique(techset) : std::nullopt;
		const auto index = technique ? asset->stateBitsEntry[technique->type] : 0xFF;
		return index < asset->stateBitsCount ? &asset->stateBitsTable[index] : nullptr;
	}

	state_definition make_state(const Material* asset, const native_techset& techset, const native_pass& pass)
	{
		state_definition state{};
		std::ranges::copy(get_state(asset, pass).loadBits, state.load_bits.begin());
		if ((state.load_bits[1] & GFXS1_DEPTHTEST_MASK) == GFXS1_DEPTHTEST_LESS)
		{
			state.load_bits[1] |= target::GFXS1_DEPTHTEST_LESSEQUAL; // no strict test
		}

		if (!is_shaded(pass.role))
		{
			state.load_bits[2] = GFXS_BLEND_ONE; // no color write
			if (pass.from_shaded)
			{
				state.load_bits[0] &= ~static_cast<std::uint32_t>(target::GFXS0_GAMMAWRITE);
				state.load_bits[1] = (state.load_bits[1] & 0x3F) | target::GFXS1_STENCIL_OPAQUE;
			}
		}
		else if (techset.variant.output != pixel_output::scene)
		{
			state.load_bits[0] = (state.load_bits[0] & ~static_cast<std::uint32_t>(GFXS0_ATEST_MASK)) | GFXS0_ATEST_DISABLE;
			state.load_bits[2] = 0x0F062162; // ONE, INVSRCALPHA
			state.load_bits[3] = techset.variant.output == pixel_output::premultiplied ? state.load_bits[2] : 0;
		}
		else if (state.load_bits[2] & GFXS_BLENDOP_RGB_MASK)
		{
			for (const auto shift : {0u, 4u})
			{
				const auto factor = state.load_bits[2] >> shift & 0xF;
				if (factor == GFXS_BLEND_SRC1ALPHA || factor == GFXS_BLEND_INVSRC1ALPHA) // the shader moves the alpha
				{
					state.load_bits[2] ^= (factor ^ (factor - GFXS_BLEND_SRC1ALPHA + GFXS_BLEND_SRCALPHA)) << shift;
				}
			}

			state.load_bits[3] = is_effect(techset.geometry) ? 0 : state.load_bits[2];
		}

		state.depth_stencil_bits = make_depth_stencil_states(state.load_bits[1]);
		if (is_shaded(pass.role))
		{
			for (auto i = 0u; i < state.blend_bits.size(); i++)
			{
				state.blend_bits[i] = state.load_bits[2 + i] & 0x0FFFFFFF;
			}
		}

		state.rasterizer_state = get_rasterizer_state(state);
		return state;
	}

	std::optional<state_definition> make_2d_state(const Material* asset, const bool is_depth_tested)
	{
		const auto* source = get_shaded_state(asset);
		if (!source)
		{
			return {};
		}

		state_definition state{};
		std::copy_n(source->loadBits, 3, state.load_bits.begin());
		if (is_depth_tested)
		{
			state.load_bits[1] = (state.load_bits[1] & ~static_cast<std::uint32_t>(target::GFXS1_DEPTHTEST_DISABLE)) | target::GFXS1_DEPTHTEST_LESSEQUAL;
		}

		state.blend_bits[0] = state.load_bits[2];
		state.depth_stencil_bits = make_depth_stencil_states(state.load_bits[1]);
		state.rasterizer_state = get_rasterizer_state(state);
		return state;
	}

	const native_techset* convert(const Material* asset, const std::optional<surface_geometry> effect, const bool scene_lit)
	{
		static std::map<std::tuple<std::string, surface_geometry, surface_variant>, std::optional<native_techset>> converted;
		static utils::memory::allocator allocator;
		const auto geometry = effect ? effect : get_geometry(asset->materialType);
		const auto* state = geometry ? get_shaded_state(asset) : nullptr;
		if (!state)
		{
			return nullptr;
		}

		const auto* source = find_loaded(ASSET_TYPE_TECHNIQUE_SET, asset->techniqueSet);
		auto variant = get_variant(asset, source, *geometry, *state);
		variant.scene_lit = scene_lit;
		const auto [entry, inserted] = converted.try_emplace({source->name, *geometry, variant});
		if (inserted)
		{
			try
			{
				entry->second = convert_techset(source, *geometry, variant, allocator);
			}
			catch (const std::exception& e)
			{
				ZONETOOL_WARNING("Techset \"%s\" of material \"%s\" is not native: %s", source->name, asset->name, e.what());
			}
		}

		return entry->second ? &*entry->second : nullptr;
	}
}
