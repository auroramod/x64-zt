#include <std_include.hpp>

#include "techset.hpp"
#include "stock.hpp"
#include "surface_shader.hpp"

#include <utils/cryptography.hpp>

namespace zonetool::iw8::converter::h1::techset
{
	namespace
	{
		namespace target = zonetool::h1;

		enum map_hash : std::uint32_t
		{
			color_map = 0xA0AB1041,
			normal_map = 0x59D30D0F,
			specular_map = 0x34ECCCB3,
			occlusion_map = 0x6001F931,
		};

		std::unordered_map<std::string, std::unique_ptr<converted>> techsets;
		std::unordered_map<std::string, std::string> failures;
		utils::memory::allocator memory;

		std::uint32_t hash_name(const std::string_view name)
		{
			std::uint32_t hash = 0;
			for (const auto c : name)
			{
				hash = (static_cast<std::uint8_t>(c) | 0x20) ^ (hash * 33);
			}

			return hash;
		}

		std::uint32_t get_arg_count(const target::MaterialPass& pass)
		{
			return pass.perPrimArgCount + pass.perObjArgCount + pass.stableArgCount;
		}

		bool is_pixel_arg(const target::MaterialShaderArgument& arg, const std::uint8_t type)
		{
			return arg.type == type && arg.shader == target::MTL_SHADER_STAGE_PIXEL;
		}

		bool is_replaced_map(const std::uint32_t hash)
		{
			return hash == color_map || hash == normal_map || hash == specular_map || hash == occlusion_map;
		}

		std::string read_program(const MaterialPixelShader* handle)
		{
			const auto* shader = handle ? static_cast<const MaterialPixelShader*>(db_find_asset(ASSET_TYPE_PIXELSHADER, handle->name)) : nullptr;
			if (!shader || !shader->prog.loadDef.program)
			{
				throw std::runtime_error("the lit pixel shader is not loaded");
			}

			return {shader->prog.loadDef.program, shader->prog.loadDef.programSize};
		}

		class builder
		{
		public:
			builder(const MaterialTechnique* technique, const std::set<std::uint32_t>& srgb_textures, converted& out)
				: source_(surface_shader::extract(read_program(technique->pixelShader))), srgb_textures_(srgb_textures), out_(out)
			{
				const auto count = technique->perPrimArgCount + technique->perObjArgCount + technique->stableArgCount;
				for (const auto& arg : std::span(technique->args, count))
				{
					if (arg.type == MTL_ARG_MATERIAL_TEXTURE && this->source_.textures.contains(arg.dest))
					{
						this->index_of_slot_[arg.dest] = arg.index;
						this->out_.textures[arg.index] = hash_name(std::format("iw8Map{}", arg.index));
					}
				}

				for (const auto slot : this->source_.textures)
				{
					if (!this->index_of_slot_.contains(slot))
					{
						throw std::runtime_error(std::format("the surface reads the engine texture t{}", slot));
					}
				}
			}

			void run()
			{
				const auto* light = stock::find_techset(this->out_.light);
				if (!light)
				{
					throw std::runtime_error(std::format("H1 techset \"{}\" is missing", this->out_.light));
				}

				auto* result = memory.allocate<target::MaterialTechniqueSet>();
				*result = *light;
				result->name = memory.duplicate_string(this->out_.name);
				for (auto i = 0; i < target::TECHNIQUE_COUNT; i++)
				{
					constexpr auto variant_size = target::TECHNIQUE_INSTANCED_ZPREPASS - target::TECHNIQUE_ZPREPASS;
					const auto is_debug = i % variant_size == target::TECHNIQUE_DEBUG_BUMPMAP;
					result->techniques[i] = light->techniques[i] && !is_debug ? this->convert(light->techniques[i], i) : nullptr;
				}

				this->out_.techset = result;
				this->out_.constant_rows = this->source_.constant_rows;
				stock::dump_shaders(light);
				target::techset::dump(result);
			}

		private:
			surface_shader::surface source_;
			const std::set<std::uint32_t>& srgb_textures_;
			converted& out_;
			std::map<std::uint32_t, std::uint32_t> index_of_slot_;
			std::unordered_map<std::string, std::pair<target::MaterialTechnique*, bool>> techniques_;
			std::unordered_map<std::string, surface_shader::joined> shaders_;

			std::string get_suffix() const
			{
				return this->out_.name.substr(this->out_.name.rfind('_'));
			}

			target::MaterialTechnique* convert(const target::MaterialTechnique* light, const std::int32_t index)
			{
				auto [entry, inserted] = this->techniques_.try_emplace(light->hdr.name);
				if (inserted)
				{
					entry->second = this->join_technique(light);
				}

				if (entry->second.second)
				{
					this->out_.joined.insert(index);
				}

				return entry->second.first;
			}

			std::pair<target::MaterialTechnique*, bool> join_technique(const target::MaterialTechnique* light)
			{
				const auto size = sizeof(target::MaterialTechniqueHeader) + sizeof(target::MaterialPass) * light->hdr.passCount;
				auto* technique = reinterpret_cast<target::MaterialTechnique*>(memory.allocate_array<std::uint8_t>(size));
				std::memcpy(technique, light, size);

				auto joined = false;
				for (auto i = 0; i < technique->hdr.passCount; i++)
				{
					joined |= this->join_pass(technique->passArray[i]);
				}

				if (joined)
				{
					technique->hdr.name = memory.duplicate_string(light->hdr.name + this->get_suffix());
				}

				return {technique, joined};
			}

			bool join_pass(target::MaterialPass& pass)
			{
				surface_shader::light_slots slots;
				std::set<std::uint32_t> textures{1, 2, 3}; // probe and lightmaps, bound without args (0x1405C10B0)
				std::set<std::uint32_t> samplers{1, 2, 3};
				for (const auto& arg : std::span(pass.args, get_arg_count(pass)))
				{
					const auto is_map = is_pixel_arg(arg, target::MTL_ARG_MATERIAL_TEXTURE);
					if (is_map && is_replaced_map(arg.u.nameHash))
					{
						auto& slot = arg.u.nameHash == color_map ? slots.color : arg.u.nameHash == normal_map ? slots.normal
							: arg.u.nameHash == specular_map ? slots.specular : slots.occlusion;
						slot = arg.dest;
					}
					else if (is_map || is_pixel_arg(arg, target::MTL_ARG_CODE_TEXTURE))
					{
						textures.insert(arg.dest);
					}
					else if (is_pixel_arg(arg, target::MTL_ARG_CODE_SAMPLER)
						|| (is_pixel_arg(arg, target::MTL_ARG_MATERIAL_SAMPLER) && !is_replaced_map(arg.u.nameHash)))
					{
						samplers.insert(arg.dest);
					}
				}

				if (!pass.pixelShader || (!slots.color && !slots.normal && !slots.specular && !slots.occlusion))
				{
					return false;
				}

				for (const auto slot : {slots.color, slots.normal, slots.specular, slots.occlusion})
				{
					if (slot)
					{
						textures.erase(*slot);
					}
				}

				const std::string light_name = pass.pixelShader->name;
				const auto extension = std::min(light_name.size(), light_name.find('.'));
				const auto name = light_name.substr(0, extension) + this->get_suffix() + light_name.substr(extension);
				auto [entry, inserted] = this->shaders_.try_emplace(name);
				if (inserted)
				{
					const auto light = stock::find_pixel_shader(light_name);
					if (light.empty())
					{
						throw std::runtime_error(std::format("H1 pixel shader \"{}\" is missing", light_name));
					}

					entry->second = surface_shader::join(this->source_, light, slots, this->srgb_textures_, textures, samplers);
					this->dump_shader(name, entry->second.bytecode);
				}

				pass.pixelShader = memory.allocate<target::MaterialPixelShader>();
				pass.pixelShader->name = memory.duplicate_string(name);
				pass.customBufferFlags |= target::CUSTOM_BUFFER_MATERIAL;
				this->write_args(pass, entry->second);
				return true;
			}

			static void dump_shader(const std::string& name, std::string& bytecode)
			{
				target::MaterialPixelShader shader{};
				shader.name = name.data();
				shader.prog.loadDef.program = reinterpret_cast<unsigned char*>(bytecode.data());
				shader.prog.loadDef.programSize = static_cast<std::uint32_t>(bytecode.size());
				target::pixel_shader::dump(&shader);
			}

			void write_args(target::MaterialPass& pass, const surface_shader::joined& shader) const
			{
				const auto first_count = static_cast<std::size_t>(pass.perPrimArgCount + pass.perObjArgCount);
				std::vector<target::MaterialShaderArgument> stable;
				for (const auto& arg : std::span(pass.args + first_count, pass.stableArgCount))
				{
					const auto is_material = is_pixel_arg(arg, target::MTL_ARG_MATERIAL_TEXTURE) || is_pixel_arg(arg, target::MTL_ARG_MATERIAL_SAMPLER);
					if (!is_material || !is_replaced_map(arg.u.nameHash))
					{
						stable.push_back(arg);
					}
				}

				const auto add = [&](const std::uint8_t type, const std::uint32_t dest, const std::uint32_t slot)
				{
					target::MaterialShaderArgument arg{};
					arg.type = type;
					arg.shader = target::MTL_SHADER_STAGE_PIXEL;
					arg.dest = static_cast<unsigned short>(dest);
					arg.u.nameHash = this->out_.textures.at(this->index_of_slot_.at(slot));
					stable.push_back(arg);
				};
				std::set<std::uint32_t> set_samplers;
				for (const auto& [slot, dest] : shader.textures)
				{
					add(target::MTL_ARG_MATERIAL_TEXTURE, dest, slot);
					const auto sampler = this->source_.sampler_of_texture.find(slot);
					if (sampler != this->source_.sampler_of_texture.end() && set_samplers.insert(sampler->second).second)
					{
						add(target::MTL_ARG_MATERIAL_SAMPLER, shader.samplers.at(sampler->second), slot);
					}
				}

				std::ranges::stable_sort(stable, {}, [](const target::MaterialShaderArgument& arg)
				{
					const auto is_named = arg.type == target::MTL_ARG_MATERIAL_CONST || arg.type == target::MTL_ARG_MATERIAL_TEXTURE
						|| arg.type == target::MTL_ARG_MATERIAL_SAMPLER;
					return std::pair(arg.type, is_named ? arg.u.nameHash : 0u);
				});

				auto* args = memory.allocate_array<target::MaterialShaderArgument>(first_count + stable.size());
				std::copy_n(pass.args, first_count, args);
				std::ranges::copy(stable, args + first_count);
				pass.args = args;
				pass.stableArgCount = static_cast<std::uint8_t>(stable.size());
			}
		};
	}

	const MaterialTechnique* find_technique(const MaterialTechniqueSet* techset, const std::uint32_t type)
	{
		auto index = 0u;
		for (auto i = 0u; i < std::size(techset->techniqueMask.mask) * 64; i++)
		{
			if (!(techset->techniqueMask.mask[i / 64] >> (i % 64) & 1))
			{
				continue;
			}

			if (i == type)
			{
				return techset->maskedTechniques[index];
			}

			index++;
		}

		return nullptr;
	}

	const converted& get(const MaterialTechnique* technique, const std::set<std::uint32_t>& srgb_textures, const std::string& light)
	{
		std::string key = technique->pixelShader ? technique->pixelShader->name : "";
		for (const auto texture : srgb_textures)
		{
			key += std::format(",{}", texture);
		}

		const auto name = std::format("iw8_{}_{}", light, utils::cryptography::sha1::compute(key, true).substr(0, 8));
		auto [entry, inserted] = techsets.try_emplace(name);
		if (inserted)
		{
			auto result = std::make_unique<converted>();
			result->name = name;
			result->light = light;
			try
			{
				builder(technique, srgb_textures, *result).run();
				entry->second = std::move(result);
			}
			catch (const std::exception& e)
			{
				failures[name] = e.what();
			}
		}

		if (!entry->second)
		{
			throw std::runtime_error(failures.at(name));
		}

		return *entry->second;
	}

	void clear()
	{
		techsets.clear();
		failures.clear();
		memory.clear();
	}
}
