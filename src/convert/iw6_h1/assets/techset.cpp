#include <std_include.hpp>
#include "../include.hpp"
#include "techset.hpp"

#include "domainshader.hpp"
#include "hullshader.hpp"
#include "pixelshader.hpp"
#include "vertexdecl.hpp"
#include "vertexshader.hpp"
#include "techset/ambient_sun.hpp"
#include "techset/light_merge.hpp"
#include "techset/light_scale.hpp"
#include "techset/light_setup.hpp"
#include "techset/ocean.hpp"
#include "techset/shader_args.hpp"
#include "techset/shader_program.hpp"
#include "techset/source_maps.hpp"

#include <h1/assets/pixelshader.hpp>
#include <h1/assets/techset.hpp>

namespace zonetool::iw6::converter::h1::techset
{
	namespace
	{
		void convert_pass_args(const MaterialTechnique* technique, const MaterialPass& pass, zonetool::h1::MaterialPass& new_pass,
			const std::uint32_t tech_index, utils::memory::allocator& allocator)
		{
			auto args = convert_args(technique, pass, tech_index, allocator);
			add_missing_stable_dests(pass.pixelShader, args.stable_args, allocator);

			if (std::string{technique->hdr.name}.contains("ocean"))
			{
				add_ocean_eye_offset(pass, new_pass, args.stable_args, allocator);
			}

			set_pass_args(new_pass, args, allocator);
		}

		zonetool::h1::MaterialPixelShader* convert_light_shader(MaterialPixelShader* shader, const zonetool::h1::MaterialPass& new_pass, utils::memory::allocator& allocator)
		{
			auto* new_shader = pixelshader::convert(shader, allocator);
			const auto program = get_program(shader);
			if (const auto scaled_program = scale_light_colors(program, new_pass); scaled_program != program)
			{
				new_shader = create_shader<zonetool::h1::MaterialPixelShader>(scaled_program, allocator);
				new_shader->name = allocator.duplicate_string(game::add_source_postfix(std::format("{}_{}", shader->name, new_shader->name), game::iw6));
			}

			zonetool::h1::pixel_shader::dump(new_shader);
			return new_shader;
		}

		void convert_pass(const MaterialTechnique* technique, const MaterialPass& pass, zonetool::h1::MaterialPass& new_pass,
			const std::uint32_t tech_index, const std::uint32_t new_tech_index, utils::memory::allocator& allocator)
		{
			new_pass.customBufferFlags = convert_custom_buffer_flags(pass.customBufferFlags, technique->hdr.name);
			copy_pass_zone_fields(pass, new_pass);

			if (pass.vertexShader)
			{
				new_pass.vertexShader = vertexshader::convert(pass.vertexShader, allocator);
			}

			if (pass.vertexDecl)
			{
				new_pass.vertexDecl = vertexdecl::convert(pass.vertexDecl, allocator);
			}

			if (pass.hullShader)
			{
				new_pass.hullShader = hullshader::convert(pass.hullShader, allocator);
			}

			if (pass.domainShader)
			{
				new_pass.domainShader = domainshader::convert(pass.domainShader, allocator);
			}

			if (pass.args)
			{
				convert_pass_args(technique, pass, new_pass, tech_index, allocator);
			}

			if (pass.pixelShader)
			{
				const auto has_lights = pass.args && pass.pixelShader->prog.loadDef.program && is_light_technique(new_tech_index);
				new_pass.pixelShader = has_lights
					? convert_light_shader(pass.pixelShader, new_pass, allocator)
					: pixelshader::convert(pass.pixelShader, allocator);
			}
		}

		zonetool::h1::MaterialTechnique* convert_technique(const MaterialTechnique* technique, const std::uint32_t tech_index, const std::uint32_t new_tech_index,
			utils::memory::allocator& allocator)
		{
			const auto size = sizeof(MaterialTechniqueHeader) + sizeof(MaterialPass) * technique->hdr.passCount;
			auto* new_technique = allocator.manual_allocate<zonetool::h1::MaterialTechnique>(size);
			std::memcpy(new_technique, technique, size);
			new_technique->hdr.name = allocator.duplicate_string(game::add_source_postfix(technique->hdr.name, game::iw6));

			for (auto i = 0; i < technique->hdr.passCount; i++)
			{
				convert_pass(technique, technique->passArray[i], new_technique->passArray[i], tech_index, new_tech_index, allocator);
			}

			return new_technique;
		}
	}

	zonetool::h1::MaterialTechniqueSet* convert(MaterialTechniqueSet* source, utils::memory::allocator& allocator)
	{
		auto* asset = scale_ambient_sun(source, allocator);
		auto* new_asset = allocator.allocate<zonetool::h1::MaterialTechniqueSet>();
		new_asset->name = allocator.duplicate_string(game::add_source_postfix(asset->name, game::iw6));
		new_asset->flags = asset->flags;
		new_asset->worldVertFormat = asset->worldVertFormat;
		new_asset->preDisplacementOnlyCount = asset->preDisplacementOnlyCount;

		std::unordered_map<const MaterialTechnique*, zonetool::h1::MaterialTechnique*> techniques;
		for (auto i = 0u; i < TECHNIQUE_COUNT; i++)
		{
			const auto* technique = asset->techniques[i];
			const auto new_index = technique_index_map.find(i);
			if (!technique || new_index == technique_index_map.end() || is_db_tech(i))
			{
				continue;
			}

			auto& new_technique = techniques[technique];
			if (!new_technique)
			{
				new_technique = convert_technique(technique, i, new_index->second, allocator);
			}

			new_asset->techniques[new_index->second] = new_technique;
		}

		merge_light_techniques(asset, new_asset, allocator);
		fill_light_techniques(new_asset);
		return new_asset;
	}

	void dump(MaterialTechniqueSet* asset)
	{
		utils::memory::allocator allocator;
		zonetool::h1::techset::dump(convert(asset, allocator));
		remove_source_csv_rows("techset", asset->name);
	}
}
