#include <std_include.hpp>

#include "havok_mesh.hpp"

#include <formats/havok_tagfile.hpp>

namespace zonetool::iw8::converter::h1::clipmap
{
	namespace
	{
		using tag_value = ::havok::tagfile::value;

		template <typename T, std::size_t N>
		std::array<T, N> read_values(const tag_value& array)
		{
			std::array<T, N> result{};
			for (auto i = 0u; i < N; i++)
			{
				if constexpr (std::is_floating_point_v<T>)
				{
					result[i] = static_cast<T>(array[i].as_float());
				}
				else
				{
					result[i] = static_cast<T>(array[i].as_int());
				}
			}

			return result;
		}

		std::size_t read_size(const tag_value& object, const char* name)
		{
			return static_cast<std::size_t>(object[name].as_int());
		}

		vec3 decode_packed_vertex(const std::uint32_t packed, const std::array<float, 6>& codec)
		{
			const std::uint32_t raw[3]{packed & 0x7FF, (packed >> 11) & 0x7FF, packed >> 22};
			vec3 result{};
			for (auto i = 0; i < 3; i++)
			{
				result[i] = codec[i] + static_cast<float>(raw[i]) * codec[3 + i];
			}

			return result;
		}

		vec3 decode_shared_vertex(const std::uint64_t packed, const std::array<float, 4>& min, const std::array<float, 4>& max)
		{
			const std::uint64_t raw[3]{packed & 0x1FFFFF, (packed >> 21) & 0x1FFFFF, packed >> 42};
			const int bits[3]{21, 21, 22};
			vec3 result{};
			for (auto i = 0; i < 3; i++)
			{
				result[i] = min[i] + static_cast<float>(raw[i]) * (max[i] - min[i]) / static_cast<float>(1ull << bits[i]);
			}

			return result;
		}

		std::vector<vec3> read_hull(const tag_value& instance)
		{
			const auto transform = read_values<float, 16>(instance["transform"]);
			const auto scale = read_values<float, 4>(instance["scale"]);
			const auto vertices = instance["shape"].deref()["vertices"];
			std::vector<vec3> result;
			for (auto i = 0u; i < vertices.size(); i++)
			{
				const auto local = read_values<float, 4>(vertices[i]);
				vec3 point{};
				for (auto axis = 0; axis < 3; axis++)
				{
					point[axis] = transform[axis] * local[0] * scale[0] + transform[4 + axis] * local[1] * scale[1]
						+ transform[8 + axis] * local[2] * scale[2] + transform[12 + axis];
				}
				if (std::ranges::find(result, point) == result.end())
				{
					result.push_back(point);
				}
			}

			return result;
		}

		source_mesh read_mesh(const tag_value& shape, const std::vector<source_tag>& tags)
		{
			if (shape.type_name() != "hknpCompressedMeshShape")
			{
				throw std::runtime_error(std::format("a collision shape is a {}", shape.type_name()));
			}

			const auto tree = shape["data"].deref()["meshTree"];
			const auto domain_min = read_values<float, 4>(tree["domain"]["min"]);
			const auto domain_max = read_values<float, 4>(tree["domain"]["max"]);
			const auto extern_shapes = shape["externShapes"];
			const auto shared_index = tree["sharedVerticesIndex"];
			const auto shared = tree["sharedVertices"];
			const auto packed = tree["packedVertices"];
			const auto primitives = tree["primitives"];
			const auto runs = tree["primitiveDataRuns"];
			const auto sections = tree["sections"];

			source_mesh result;
			for (auto i = 0u; i < sections.size(); i++)
			{
				const auto section = sections[i];
				const auto packed_count = read_size(section, "numPackedVertices");
				const auto first_packed = read_size(section, "firstPackedVertexIndex");
				const auto first_shared = read_size(section, "firstSharedVertexIndex");
				const auto first_primitive = read_size(section, "firstPrimitiveIndex");
				const auto primitive_count = read_size(section, "numPrimitives");
				const auto first_run = read_size(section, "firstDataRunIndex");
				const auto run_count = read_size(section, "numDataRuns");
				const auto page = read_size(section, "page") * 0x10000;
				const auto codec = read_values<float, 6>(section["codecParms"]);

				std::vector<source_tag> primitive_tags(primitive_count);
				for (auto j = first_run; j < first_run + run_count; j++)
				{
					const auto run = runs[j];
					const auto tag = read_size(run, "value"), first = read_size(run, "index"), count = read_size(run, "count");
					if (tag >= tags.size() || first + count > primitive_count)
					{
						throw std::runtime_error(std::format("a collision run has the tag {} of {} and the primitives {}+{} of {}", tag, tags.size(), first, count, primitive_count));
					}
					std::fill_n(primitive_tags.begin() + first, count, tags[tag]);
				}

				const auto get_vertex = [&](const std::size_t index)
				{
					if (index < packed_count)
					{
						return decode_packed_vertex(static_cast<std::uint32_t>(packed[first_packed + index].as_int()), codec);
					}

					const auto entry = static_cast<std::size_t>(shared_index[first_shared + index - packed_count].as_int());
					return decode_shared_vertex(static_cast<std::uint64_t>(shared[page + entry].as_int()), domain_min, domain_max);
				};
				for (auto j = 0u; j < primitive_count; j++)
				{
					const auto indices = read_values<std::uint8_t, 4>(primitives[first_primitive + j]["indices"]);
					const auto& tag = primitive_tags[j];
					if (indices[0] == indices[1] && indices[1] == indices[3] && indices[2] == 4)
					{
						const auto record = first_shared + indices[0] - packed_count;
						result.hulls.push_back({read_hull(extern_shapes[static_cast<std::size_t>(shared_index[record + 2].as_int())]), tag});
						continue;
					}

					const std::array points{get_vertex(indices[0]), get_vertex(indices[1]), get_vertex(indices[2]), get_vertex(indices[3])};
					result.triangles.push_back({{points[0], points[1], points[2]}, tag});
					if (indices[2] != indices[3])
					{
						result.triangles.push_back({{points[0], points[2], points[3]}, tag});
					}
				}
			}

			return result;
		}
	}

	std::vector<source_mesh> read_shape_list(const std::string_view tagfile)
	{
		const ::havok::tagfile::file file(tagfile);
		const auto list = file.root();
		const auto source_tags = list["shapeTagData"];
		std::vector<source_tag> tags;
		for (auto i = 0u; i < source_tags.size(); i++)
		{
			tags.push_back({static_cast<std::uint32_t>(source_tags[i]["collisionFilterInfo"].as_int()), static_cast<std::uint32_t>(source_tags[i]["userData"].as_int())});
		}

		const auto shapes = list["shapes"];
		std::vector<source_mesh> result;
		for (auto i = 0u; i < shapes.size(); i++)
		{
			result.push_back(read_mesh(shapes[i].deref(), tags));
		}

		return result;
	}
}
