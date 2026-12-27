#include <std_include.hpp>

#include "material.hpp"
#include "gfximage.hpp"
#include "stock.hpp"
#include "surface_shader.hpp"
#include "techset.hpp"

namespace zonetool::iw8::converter::h1::material
{
	namespace
	{
		namespace target = zonetool::h1;

		constexpr std::uint32_t brdf_table = 0xCD7DF742;

		std::unordered_map<std::string, bool> dumped_materials;

		const MaterialTextureDef* find_texture(const Material* asset, const std::uint32_t index)
		{
			const std::span textures(asset->textureTable, asset->textureCount);
			const auto texture = std::ranges::find_if(textures, [&](const MaterialTextureDef& def) { return def.index == index; });
			return texture == textures.end() ? nullptr : &*texture;
		}

		std::set<std::uint32_t> find_srgb_textures(const Material* asset, const MaterialTechnique* technique)
		{
			std::set<std::uint32_t> result;
			const auto count = technique->perPrimArgCount + technique->perObjArgCount + technique->stableArgCount;
			for (const auto& arg : std::span(technique->args, count))
			{
				const auto* texture = arg.type == MTL_ARG_MATERIAL_TEXTURE ? find_texture(asset, arg.index) : nullptr;
				if (texture && texture->image && gfximage::is_srgb(texture->image))
				{
					result.insert(arg.dest);
				}
			}

			return result;
		}

		std::uint8_t get_sampler_state(const GfxImage* image)
		{
			std::uint8_t result = target::SAMPLER_FILTER_ANISO16X | target::SAMPLER_MIPMAP_LINEAR;
			result |= image->flags & IMG_DISK_FLAG_CLAMP_U ? target::SAMPLER_CLAMP_U : 0;
			result |= image->flags & IMG_DISK_FLAG_CLAMP_V ? target::SAMPLER_CLAMP_V : 0;
			return result;
		}

		void write_textures(const Material* asset, const techset::converted& techset, const target::Material* stock, target::Material* material,
			utils::memory::allocator& allocator)
		{
			std::map<std::uint32_t, target::MaterialTextureDef> textures;
			for (const auto& texture : std::span(stock->textureTable, stock->textureCount))
			{
				const auto is_used = std::ranges::any_of(techset.techset->techniques, [&](const target::MaterialTechnique* technique)
				{
					return technique && std::ranges::any_of(std::span(technique->passArray, technique->hdr.passCount), [&](const target::MaterialPass& pass)
					{
						const auto count = pass.perPrimArgCount + pass.perObjArgCount + pass.stableArgCount;
						return std::ranges::any_of(std::span(pass.args, count), [&](const target::MaterialShaderArgument& arg)
						{
							return arg.type == target::MTL_ARG_MATERIAL_TEXTURE && arg.u.nameHash == texture.nameHash;
						});
					});
				});
				if (is_used && texture.nameHash == brdf_table)
				{
					textures.emplace(texture.nameHash, texture);
					add_csv_row("image", texture.u.image->name, true);
				}
				else if (is_used)
				{
					throw std::runtime_error(std::format("an unjoined technique reads the material texture {:08x}", texture.nameHash));
				}
			}

			for (const auto& [index, hash] : techset.textures)
			{
				const auto* source = find_texture(asset, index);
				if (!source || !source->image)
				{
					throw std::runtime_error(std::format("the material has no texture {}", index));
				}

				target::MaterialTextureDef texture{};
				texture.nameHash = hash;
				texture.nameStart = 'i';
				texture.nameEnd = static_cast<char>('0' + index % 10);
				texture.semantic = target::TS_2D;
				texture.samplerState = get_sampler_state(source->image);
				texture.u.image = allocator.allocate<target::GfxImage>();
				texture.u.image->name = allocator.duplicate_string(gfximage::dump(source->image));
				textures.emplace(hash, texture);
			}

			material->textureCount = static_cast<unsigned char>(textures.size());
			material->textureTable = allocator.allocate_array<target::MaterialTextureDef>(textures.size());
			std::ranges::copy(textures | std::views::values, material->textureTable);
		}

		std::string_view get_constants(const Material* asset, const std::uint32_t technique)
		{
			const auto index = asset->constantBufferIndex ? asset->constantBufferIndex[technique] : 0xFF;
			if (index >= asset->constantBufferCount)
			{
				return {};
			}

			const auto& buffer = asset->constantBufferTable[index];
			return {buffer.psData, buffer.psDataSize};
		}

		void write_constants(const std::string_view constants, const techset::converted& techset, target::Material* material, utils::memory::allocator& allocator)
		{
			const auto size = techset.constant_rows * sizeof(vec4_t);
			if (constants.size() < size)
			{
				throw std::runtime_error(std::format("the material has {} constant bytes, its shader reads {}", constants.size(), size));
			}

			std::set<std::uint8_t> joined_buffers;
			auto count = material->constantBufferCount;
			for (const auto technique : techset.joined)
			{
				auto& index = material->constantBufferIndex[technique];
				if (index == 0xFF)
				{
					index = material->constantBufferCount;
					count = material->constantBufferCount + 1;
				}
				joined_buffers.insert(index);
			}

			auto* buffers = allocator.allocate_array<target::MaterialConstantBufferDef>(count);
			std::copy_n(material->constantBufferTable, material->constantBufferCount, buffers);
			constexpr auto stock_size = surface_shader::stock_constant_rows * sizeof(vec4_t);
			for (const auto index : joined_buffers)
			{
				auto& buffer = buffers[index];
				auto* data = allocator.allocate_array<unsigned char>(stock_size + size);
				if (buffer.psData)
				{
					std::copy_n(buffer.psData, std::min<std::size_t>(buffer.psDataSize, stock_size), data);
				}

				std::ranges::copy(constants.substr(0, size), data + stock_size);
				buffer.psData = data;
				buffer.psDataSize = static_cast<unsigned int>(stock_size + size);
			}

			material->constantBufferTable = buffers;
			material->constantBufferCount = count;
		}

		void convert(const Material* asset)
		{
			const auto* source = asset->techniqueSet ? static_cast<const MaterialTechniqueSet*>(db_find_asset(ASSET_TYPE_TECHNIQUE_SET, asset->techniqueSet->name)) : nullptr;
			if (!source || !source->maskedTechniques)
			{
				throw std::runtime_error("its techset is not loaded");
			}

			if (asset->cameraRegion != CAMERA_REGION_LIT_OPAQUE)
			{
				throw std::runtime_error("only opaque materials are converted"); // TODO: alpha test, blend, decal, emissive
			}

			const auto* technique = techset::find_technique(source, TECHNIQUE_LIT_FORWARDPLUS_BITMASK);
			if (!technique)
			{
				throw std::runtime_error("its techset has no lit technique");
			}

			const auto* light = asset->materialType & MTL_TYPE_MODEL ? "mc_l_sm_lmpb_r0c0n0sd0om0_nfwpf" : "wc_l_sm_lmpb_r0c0n0sd0om0_nfwpf";
			const auto& techset = techset::get(technique, find_srgb_textures(asset, technique), light);
			const auto* stock = stock::find_material(techset.light);
			if (!stock)
			{
				throw std::runtime_error(std::format("no H1 material has the techset \"{}\"", techset.light));
			}

			utils::memory::allocator allocator;
			auto* material = allocator.allocate<target::Material>();
			*material = *stock;
			material->info.name = asset->name;
			material->info.surfaceTypeBits = static_cast<target::SurfaceTypeBits>(0); // TODO: convert the surface type
			material->techniqueSet = techset.techset;
			write_textures(asset, techset, stock, material, allocator);
			write_constants(get_constants(asset, TECHNIQUE_LIT_FORWARDPLUS_BITMASK), techset, material, allocator);
			stock::dump_material(material, techset.light);
			add_csv_row("techset", techset.name);
			add_csv_row("material", asset->name);
		}
	}

	bool dump(const Material* handle)
	{
		const auto [entry, inserted] = dumped_materials.try_emplace(handle->name, false);
		if (!inserted)
		{
			return entry->second;
		}

		try
		{
			const auto* asset = static_cast<const Material*>(db_find_asset(ASSET_TYPE_MATERIAL, handle->name));
			if (!asset)
			{
				throw std::runtime_error("it is not loaded");
			}

			convert(asset);
			entry->second = true;
		}
		catch (const std::exception& e)
		{
			ZONETOOL_ERROR("Material \"%s\" is not converted: %s", handle->name, e.what());
		}

		return entry->second;
	}
}
