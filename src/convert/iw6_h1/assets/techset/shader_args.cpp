#include <std_include.hpp>

#include "../../include.hpp"
#include "../rawfile.hpp"
#include "light_setup.hpp"
#include "shader_args.hpp"
#include "shader_program.hpp"
#include "source_maps.hpp"

#include <formats/shaders/dxbc.hpp>

namespace zonetool::iw6::converter::h1::techset
{
	namespace
	{
		bool is_const_arg(const zonetool::h1::MaterialShaderArgument& arg)
		{
			return arg.type == zonetool::h1::MTL_ARG_CODE_CONST ||
				arg.type == zonetool::h1::MTL_ARG_LITERAL_CONST ||
				arg.type == zonetool::h1::MTL_ARG_MATERIAL_CONST;
		}

		std::optional<std::uint16_t> get_light_array_const(const std::uint16_t index, const std::uint32_t tech_index)
		{
			const std::array<std::uint16_t, 7> light_arrays
			{
				zonetool::h1::CONST_SRC_CODE_LIGHT_POSITION_DB_ARRAY_0,
				zonetool::h1::CONST_SRC_CODE_LIGHT_DIFFUSE_DB_ARRAY_0,
				zonetool::h1::CONST_SRC_CODE_LIGHT_SPECULAR_DB_ARRAY_0,
				zonetool::h1::CONST_SRC_CODE_LIGHT_SPOTDIR_DB_ARRAY_0,
				zonetool::h1::CONST_SRC_CODE_LIGHT_SPOTFACTORS_DB_ARRAY_0,
				zonetool::h1::CONST_SRC_CODE_LIGHT_FALLOFF_PLACEMENT_DB_ARRAY_0,
				zonetool::h1::CONST_SRC_CODE_LIGHT_CUCOLORIS_ANIM_DB_ARRAY_0,
			};

			const auto field = static_cast<std::size_t>(index - CONST_SRC_CODE_LIGHT_POSITION);
			if (field >= light_arrays.size() * 4)
			{
				return {};
			}

			const auto light_array = light_arrays[field % light_arrays.size()];
			const auto is_db_cucoloris = is_db_tech(tech_index) && light_array == zonetool::h1::CONST_SRC_CODE_LIGHT_CUCOLORIS_ANIM_DB_ARRAY_0;
			if (!get_light_setup(tech_index) && !is_db_cucoloris)
			{
				return {};
			}

			return static_cast<std::uint16_t>(light_array + field / light_arrays.size());
		}

		bool compare_args(const zonetool::h1::MaterialShaderArgument& a, const zonetool::h1::MaterialShaderArgument& b)
		{
			if (a.type != b.type)
			{
				return a.type < b.type;
			}

			const auto is_sorted_by_dest = a.type <= zonetool::h1::MTL_ARG_LITERAL_CONST && a.type != zonetool::h1::MTL_ARG_MATERIAL_CONST;
			if (!is_sorted_by_dest && a.u.codeSampler != b.u.codeSampler)
			{
				return a.u.codeSampler < b.u.codeSampler;
			}

			return a.dest < b.dest;
		}

		bool is_code_arg(const zonetool::h1::MaterialShaderArgument& arg)
		{
			return arg.type == zonetool::h1::MTL_ARG_CODE_CONST ||
				arg.type == zonetool::h1::MTL_ARG_CODE_TEXTURE ||
				arg.type == zonetool::h1::MTL_ARG_CODE_SAMPLER;
		}

		zonetool::h1::MaterialShaderArgument convert_arg(const MaterialTechnique* technique, const MaterialShaderArgument& arg, const std::uint32_t tech_index,
			bool& ssr, utils::memory::allocator& allocator)
		{
			zonetool::h1::MaterialShaderArgument new_arg{};
			std::memcpy(&new_arg, &arg, sizeof(zonetool::h1::MaterialShaderArgument));

			const auto set_literal = [&](const std::array<float, 4>& value)
			{
				new_arg.type = zonetool::h1::MTL_ARG_LITERAL_CONST;
				new_arg.u.literalConst = allocator.allocate_array<float>(4);
				std::ranges::copy(value, new_arg.u.literalConst);
			};

			switch (arg.type)
			{
			case MTL_ARG_CODE_CONST:
			{
				const auto source = arg.u.codeConst.index;
				if (const auto light_const = get_light_array_const(source, tech_index))
				{
					new_arg.u.codeConst.index = *light_const;
				}
				else if (const auto iter = const_src_code_map.find(source); iter != const_src_code_map.end())
				{
					const auto index = iter->second;
					if (index >= zonetool::h1::CONST_SRC_CODE_SSR_PREV_FRAME_VIEWPROJECTION_MATRIX_R0 &&
						index <= zonetool::h1::CONST_SRC_CODE_SSR_CLIP_TO_FADE_SCALE_OFFSET_PS &&
						index != zonetool::h1::CONST_SRC_CODE_PREV_EYEPOSITION_TRANSFORM &&
						index != zonetool::h1::CONST_SRC_CODE_CLIP_SPACE_LOOKUP_SCALE_AND_OFFSET)
					{
						ssr = true;
					}

					new_arg.u.codeConst.index = index;
				}
				else if (source == CONST_SCR_CODE_HDR_SKY_INTENSITY)
				{
					set_literal(rawfile::get_sky_intensity());
				}
				else if (const auto hardcoded = hardcoded_consts.find(source); hardcoded != hardcoded_consts.end())
				{
					set_literal(hardcoded->second);
				}
				else
				{
					ZONETOOL_ERROR("Unable to map code constant %d for technique '%s'!", source, technique->hdr.name);
					set_literal({});
				}
				break;
			}
			case MTL_ARG_CODE_TEXTURE:
			case MTL_ARG_CODE_SAMPLER:
			{
				const auto iter = texture_src_code_map.find(arg.u.codeConst.index);
				if (iter == texture_src_code_map.end())
				{
					ZONETOOL_ERROR("Unable to map code sampler %d for technique '%s'!", arg.u.codeConst.index, technique->hdr.name);
					new_arg.u.codeConst.index = zonetool::h1::TEXTURE_SRC_CODE_BLACK;
					break;
				}

				new_arg.u.codeConst.index = ssr && iter->second == zonetool::h1::TEXTURE_SRC_CODE_RESOLVED_SCENE
					? static_cast<std::uint16_t>(zonetool::h1::TEXTURE_SRC_CODE_SSR_BUFFER)
					: iter->second;
				break;
			}
			}

			return new_arg;
		}
	}

	std::uint16_t get_arg_rows(const zonetool::h1::MaterialShaderArgument& arg)
	{
		return arg.type == zonetool::h1::MTL_ARG_CODE_CONST ? arg.u.codeConst.rowCount : 1;
	}

	std::uint16_t get_next_free_dest(const std::vector<zonetool::h1::MaterialShaderArgument>& args)
	{
		std::uint16_t dest = 0;
		for (const auto& arg : args)
		{
			if (arg.type == zonetool::h1::MTL_ARG_CODE_CONST || arg.type == zonetool::h1::MTL_ARG_LITERAL_CONST)
			{
				dest = std::max(dest, static_cast<std::uint16_t>(arg.dest + get_arg_rows(arg)));
			}
		}

		return dest;
	}

	void calculate_cb_sizes(const zonetool::h1::MaterialPass& pass, std::uint32_t* cb_sizes, const shader_type_flag_e shader_flag)
	{
		const auto object_begin = pass.perPrimArgCount;
		const auto stable_begin = object_begin + pass.perObjArgCount;
		for (auto i = 0; i < stable_begin + pass.stableArgCount; i++)
		{
			const auto& arg = pass.args[i];
			if ((arg.shader & shader_flag) == 0 || !is_const_arg(arg))
			{
				continue;
			}

			const auto buffer = i < object_begin ? primitive
				: i < stable_begin ? object
				: arg.type == zonetool::h1::MTL_ARG_MATERIAL_CONST ? stable_material : stable;
			cb_sizes[buffer] = std::max(cb_sizes[buffer], static_cast<std::uint32_t>(arg.dest + get_arg_rows(arg)));
		}
	}

	void add_const_arg(std::uint8_t shader, std::uint16_t dest, std::uint16_t index, std::vector<zonetool::h1::MaterialShaderArgument>& args)
	{
		auto arg = zonetool::h1::MaterialShaderArgument{};
		arg.type = zonetool::h1::MTL_ARG_CODE_CONST;
		arg.shader = shader;
		arg.dest = dest;
		arg.u.codeConst.index = index;
		arg.u.codeConst.firstRow = 0;
		arg.u.codeConst.rowCount = 1;
		args.push_back(arg);
	}

	void add_missing_stable_dests(const MaterialPixelShader* shader, std::vector<zonetool::h1::MaterialShaderArgument>& stable_args, utils::memory::allocator& allocator)
	{
		const auto program = get_program(shader);
		if (program.empty())
		{
			return;
		}

		std::unordered_set<std::uint32_t> dests;
		for (const auto& arg : stable_args)
		{
			if ((arg.shader & shader_flag_pixel_shader) != 0 &&
				(arg.type == zonetool::h1::MTL_ARG_CODE_CONST || arg.type == zonetool::h1::MTL_ARG_LITERAL_CONST))
			{
				for (auto row = 0; row < get_arg_rows(arg); row++)
				{
					dests.insert(arg.dest + row);
				}
			}
		}

		auto shader_object = alys::shader::shader_object::parse(program);
		for (const auto& instruction : shader_object.get_instructions())
		{
			if (instruction.opcode.type == D3D10_SB_OPCODE_DCL_CONSTANT_BUFFER)
			{
				continue;
			}

			for (const auto& operand : instruction.operands)
			{
				if (operand.type != D3D10_SB_OPERAND_TYPE_CONSTANT_BUFFER || operand.indices[0].value.uint32 != stable)
				{
					continue;
				}

				if (const auto dest = operand.indices[1].value.uint32; dests.insert(dest).second)
				{
					zonetool::h1::MaterialShaderArgument arg{};
					arg.type = zonetool::h1::MTL_ARG_LITERAL_CONST;
					arg.shader = shader_flag_pixel_shader;
					arg.dest = static_cast<std::uint16_t>(dest);
					arg.u.literalConst = allocator.allocate_array<float>(4);
					stable_args.push_back(arg);
				}
			}
		}
	}

	converted_args_t convert_args(const MaterialTechnique* technique, const MaterialPass& pass, const std::uint32_t tech_index, utils::memory::allocator& allocator)
	{
		converted_args_t args{};
		const auto object_begin = pass.perPrimArgCount;
		const auto stable_begin = object_begin + pass.perObjArgCount;

		auto ssr = false;
		for (auto i = 0; i < stable_begin + pass.stableArgCount; i++)
		{
			const auto arg = convert_arg(technique, pass.args[i], tech_index, ssr, allocator);
			if (i >= stable_begin)
			{
				args.stable_args.push_back(arg);
			}
			else if (is_code_arg(arg))
			{
				(i < object_begin ? args.prim_args : args.obj_args).push_back(arg);
			}
		}

		return args;
	}

	void set_pass_args(zonetool::h1::MaterialPass& pass, converted_args_t& args, utils::memory::allocator& allocator)
	{
		const auto arg_count = args.prim_args.size() + args.obj_args.size() + args.stable_args.size();
		pass.args = allocator.allocate_array<zonetool::h1::MaterialShaderArgument>(arg_count);

		auto* new_arg = pass.args;
		const auto add_args = [&](std::vector<zonetool::h1::MaterialShaderArgument>& new_args, unsigned char& count, unsigned short& size)
		{
			if (new_args.size() > std::numeric_limits<unsigned char>::max())
			{
				ZONETOOL_ERROR("Too many shader arguments: %zu", new_args.size());
			}

			std::ranges::sort(new_args, compare_args);
			count = static_cast<unsigned char>(new_args.size());
			for (const auto& arg : new_args)
			{
				if (arg.type == zonetool::h1::MTL_ARG_CODE_CONST || arg.type == zonetool::h1::MTL_ARG_LITERAL_CONST)
				{
					size = std::max(size, static_cast<unsigned short>((arg.dest + get_arg_rows(arg)) * 16));
				}

				*new_arg++ = arg;
			}
		};

		add_args(args.prim_args, pass.perPrimArgCount, pass.perPrimArgSize);
		add_args(args.obj_args, pass.perObjArgCount, pass.perObjArgSize);
		add_args(args.stable_args, pass.stableArgCount, pass.stableArgSize);
	}

	unsigned int convert_custom_buffer_flags(unsigned int flags, const char* technique_name)
	{
		unsigned int out_flags = 0;
		unsigned int known_flags = CUSTOM_BUFFER_UNKNOWN800;
		const auto convert_flag = [&](const unsigned int in_flag, const unsigned int out_flag)
		{
			known_flags |= in_flag;
			if (flags & in_flag)
			{
				out_flags |= out_flag;
			}
		};

		convert_flag(CUSTOM_BUFFER_PER_PRIM, zonetool::h1::CUSTOM_BUFFER_PER_PRIM);
		convert_flag(CUSTOM_BUFFER_PER_OBJECT, zonetool::h1::CUSTOM_BUFFER_PER_OBJECT);
		convert_flag(CUSTOM_BUFFER_PER_STABLE, zonetool::h1::CUSTOM_BUFFER_PER_STABLE);
		convert_flag(CUSTOM_BUFFER_MATERIAL, zonetool::h1::CUSTOM_BUFFER_MATERIAL);
		convert_flag(CUSTOM_BUFFER_SUBDOMAIN, zonetool::h1::CUSTOM_BUFFER_SUBDOMAIN);
		convert_flag(CUSTOM_BUFFER_REACTIVE_MOTION, zonetool::h1::CUSTOM_BUFFER_REACTIVE_MOTION);
		convert_flag(CUSTOM_BUFFER_REACTIVE_TURBULENCE_EFFECTORS, zonetool::h1::CUSTOM_BUFFER_REACTIVE_TURBULENCE_EFFECTORS);
		convert_flag(CUSTOM_BUFFER_SMODEL_WORLDMATRIX, zonetool::h1::CUSTOM_BUFFER_SMODEL_WORLDMATRIX);
		convert_flag(CUSTOM_BUFFER_SMODEL_LIGHTING, zonetool::h1::CUSTOM_BUFFER_SMODEL_LIGHTING);
		convert_flag(CUSTOM_BUFFER_SMODEL_AMBIENT, zonetool::h1::CUSTOM_BUFFER_SMODEL_AMBIENT);
		convert_flag(CUSTOM_BUFFER_SKINNED_CACHED_PREV_FRAME, zonetool::h1::CUSTOM_BUFFER_SKINNED_CACHED_PREV_FRAME);
		convert_flag(CUSTOM_BUFFER_SUBDIV_PATCH, zonetool::h1::CUSTOM_BUFFER_SUBDIV_PATCH);
		convert_flag(CUSTOM_BUFFER_REGULAR_PATCH_FLAGS, zonetool::h1::CUSTOM_BUFFER_REGULAR_PATCH_FLAGS);
		convert_flag(CUSTOM_BUFFER_UNKNOWN4000, zonetool::h1::CUSTOM_BUFFER_UNKNOWN2000);
		convert_flag(CUSTOM_BUFFER_UNKNOWN8000, zonetool::h1::CUSTOM_BUFFER_UNKNOWN4000);

		if (const auto unknown_flags = flags & ~known_flags; unknown_flags != 0)
		{
			ZONETOOL_ERROR("Unable to map custom buffer flags 0x%X for technique '%s'!", unknown_flags, technique_name);
		}

		return out_flags;
	}

	void copy_pass_zone_fields(const MaterialPass& pass, zonetool::h1::MaterialPass& new_pass)
	{
		new_pass.zone = pass.zone;
		new_pass.perPrimConstantBuffer = pass.perPrimConstantBuffer;
		new_pass.perObjConstantBuffer = pass.perObjConstantBuffer;
		new_pass.stableConstantBuffer = pass.stableConstantBuffer;
	}
}
