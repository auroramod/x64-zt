#include <std_include.hpp>
#include "vertexdecl.hpp"

namespace zonetool::iw5::converter::iw6
{
	namespace techset
	{
		namespace
		{
			const std::unordered_map<std::uint32_t, std::uint8_t> stream_sources =
			{
				{zonetool::iw5::STREAM_SRC_POSITION, zonetool::iw6::STREAM_SRC_POSITION},
				{zonetool::iw5::STREAM_SRC_COLOR, zonetool::iw6::STREAM_SRC_COLOR},
				{zonetool::iw5::STREAM_SRC_TEXCOORD_0, zonetool::iw6::STREAM_SRC_TEXCOORD_0},
				{zonetool::iw5::STREAM_SRC_NORMAL, zonetool::iw6::STREAM_SRC_NORMAL},
				{zonetool::iw5::STREAM_SRC_TANGENT, zonetool::iw6::STREAM_SRC_TANGENT},
				{zonetool::iw5::STREAM_SRC_TEXCOORD_1, zonetool::iw6::STREAM_SRC_TEXCOORD_1},
				{zonetool::iw5::STREAM_SRC_TEXCOORD_2, zonetool::iw6::STREAM_SRC_TEXCOORD_2},
				{zonetool::iw5::STREAM_SRC_NORMAL_TRANSFORM_0, zonetool::iw6::STREAM_SRC_NORMAL_TRANSFORM_0},
				{zonetool::iw5::STREAM_SRC_NORMAL_TRANSFORM_1, zonetool::iw6::STREAM_SRC_NORMAL_TRANSFORM_1},
			};

			const std::unordered_map<std::uint8_t, const char*> source_names =
			{
				{zonetool::iw6::STREAM_SRC_POSITION, "p"},
				{zonetool::iw6::STREAM_SRC_COLOR, "c"},
				{zonetool::iw6::STREAM_SRC_TEXCOORD_0, "t0"},
				{zonetool::iw6::STREAM_SRC_NORMAL, "n"},
				{zonetool::iw6::STREAM_SRC_TANGENT, "t"},
				{zonetool::iw6::STREAM_SRC_TEXCOORD_1, "t1"},
				{zonetool::iw6::STREAM_SRC_TEXCOORD_2, "t2"},
				{zonetool::iw6::STREAM_SRC_NORMAL_TRANSFORM_0, "n0"},
				{zonetool::iw6::STREAM_SRC_NORMAL_TRANSFORM_1, "n1"},
			};

			sm3_to_dxbc::semantic get_semantic(const std::uint32_t destination)
			{
				switch (destination)
				{
				case zonetool::iw5::STREAM_DST_POSITION:
					return {d3d9_shader::usage::position, std::uint8_t{}};
				case zonetool::iw5::STREAM_DST_NORMAL:
					return {d3d9_shader::usage::normal, std::uint8_t{}};
				case zonetool::iw5::STREAM_DST_COLOR_0:
				case zonetool::iw5::STREAM_DST_COLOR_1:
					return {d3d9_shader::usage::color, static_cast<std::uint8_t>(destination - zonetool::iw5::STREAM_DST_COLOR_0)};
				case zonetool::iw5::STREAM_DST_DEPTH:
					return {d3d9_shader::usage::depth, std::uint8_t{}};
				default:
					return {d3d9_shader::usage::texcoord, static_cast<std::uint8_t>(destination - zonetool::iw5::STREAM_DST_TEXCOORD_0)};
				}
			}

			std::uint8_t convert_destination(const std::uint32_t destination)
			{
				if (destination < zonetool::iw5::STREAM_DST_TEXCOORD_0)
				{
					return static_cast<std::uint8_t>(destination);
				}

				return static_cast<std::uint8_t>(destination - zonetool::iw5::STREAM_DST_TEXCOORD_0 + 6);
			}

			std::string get_destination_name(const std::uint32_t destination)
			{
				const auto [usage, index] = get_semantic(destination);
				switch (usage)
				{
				case d3d9_shader::usage::position:
					return "p";
				case d3d9_shader::usage::normal:
					return "n";
				case d3d9_shader::usage::color:
					return std::format("c{}", index);
				case d3d9_shader::usage::depth:
					return "d";
				default:
					return std::format("t{}", index);
				}
			}

			std::uint8_t get_mask(const sm3_to_dxbc::semantic& semantic, const bool is_lit, const bool is_world)
			{
				if (semantic.first == d3d9_shader::usage::position)
				{
					return is_lit ? 0xF : 0x7;
				}

				if (semantic == sm3_to_dxbc::semantic{d3d9_shader::usage::texcoord, std::uint8_t{}})
				{
					return is_lit && is_world ? 0xF : 0x3;
				}

				return 0xF;
			}
		}

		zonetool::iw6::MaterialVertexDeclaration* convert_vertex_decl(const MaterialVertexDeclaration* asset, const std::vector<d3d9_shader::declaration>& inputs,
			const bool is_world, utils::memory::allocator& allocator)
		{
			const auto has_input = [&](const sm3_to_dxbc::semantic& semantic)
			{
				return std::ranges::any_of(inputs, [&](const d3d9_shader::declaration& input)
				{
					return semantic == sm3_to_dxbc::semantic{input.semantic, input.semantic_index};
				});
			};

			const auto is_lit = has_input({d3d9_shader::usage::normal, std::uint8_t{}});
			const auto new_asset = allocator.allocate<zonetool::iw6::MaterialVertexDeclaration>();
			std::string name;
			std::set<sm3_to_dxbc::semantic> routed;
			for (auto i = 0u; i < asset->streamCount; i++)
			{
				const auto& stream = asset->routing.data[i];
				const auto semantic = get_semantic(stream.dest);
				if (!has_input(semantic))
				{
					continue;
				}

				auto& routing = new_asset->routing.data[new_asset->streamCount++];
				routing.source = stream_sources.at(stream.source);
				routing.dest = convert_destination(stream.dest);
				routing.mask = get_mask(semantic, is_lit, is_world);
				new_asset->hasOptionalSource |= routing.source >= zonetool::iw6::STREAM_SRC_OPTIONAL_BEGIN;
				routed.emplace(semantic);
				name += std::format("{}{}.{:x}", source_names.at(routing.source), get_destination_name(stream.dest), routing.mask);
			}

			for (const auto& input : inputs)
			{
				if (!routed.contains({input.semantic, input.semantic_index}))
				{
					throw std::runtime_error(utils::string::va("vertex declaration %s has no stream for input semantic %u %u", asset->name.get(),
						static_cast<std::uint32_t>(input.semantic), input.semantic_index));
				}
			}

			new_asset->name = allocator.duplicate_string(name);
			return new_asset;
		}
	}
}
