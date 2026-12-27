#include <std_include.hpp>

#include "xsurface.hpp"

#include <h1/assets/xsurface.hpp>
#include <iw8/assets/xsurface.hpp>
#include <iw8/xpak.hpp>

#include <shared.hpp>

namespace zonetool::iw8::converter::h1::xsurface
{
	namespace
	{
		namespace target = zonetool::h1;

		std::optional<xmodel_surfs_164_resident> read_surfaces(const XModelSurfs* asset)
		{
			if (auto repacked = xmodel_surfs::read_streamed_164(asset))
			{
				return repacked;
			}

			const auto* shared = asset->shared;
			if (!shared || !shared->dataSize)
			{
				return {};
			}

			xmodel_surfs_164_resident result;
			result.surfs.assign(asset->surfs, asset->surfs + asset->numsurfs);
			if (shared->flags & XSURFACE_SHARED_STREAMED)
			{
				auto data = xpak::read(asset->xpakEntry.key, shared->dataSize);
				if (!data)
				{
					return {};
				}

				result.data = std::move(*data);
				return result;
			}

			result.data.assign(shared->data.residentData, shared->dataSize);
			return result;
		}

		template <typename T>
		const T* data_at(const std::string& data, const unsigned int offset, const std::size_t count)
		{
			if (offset == 0xFFFFFFFF || offset > data.size() || count * sizeof(T) > data.size() - offset)
			{
				return nullptr;
			}

			return reinterpret_cast<const T*>(data.data() + offset);
		}

		std::array<float, 3> unpack_position(const std::uint64_t packed, const Bounds& bounds)
		{
			const auto scale = std::max({bounds.halfSize[0], bounds.halfSize[1], bounds.halfSize[2]});

			std::array<float, 3> position{};
			for (auto i = 0; i < 3; i++)
			{
				const auto value = static_cast<float>((packed >> (21 * i)) & 0x1FFFFF);
				position[i] = (value / 2097151.0f * 2.0f - 1.0f) * scale + bounds.midPoint[i];
			}

			return position;
		}

		tangent_frame unpack_tangent_frame(const std::uint32_t packed)
		{
			const std::array<float, 3> remaining
			{
				(static_cast<float>(packed & 0x3FF) * (2.0f / 1023.0f) - 1.0f) * 0.707107f,
				(static_cast<float>((packed >> 10) & 0x3FF) * (2.0f / 1023.0f) - 1.0f) * 0.707107f,
				(static_cast<float>((packed >> 20) & 0x1FF) * (2.0f / 511.0f) - 1.0f) * 0.707107f,
			};

			const auto remaining_length = remaining[0] * remaining[0] + remaining[1] * remaining[1] + remaining[2] * remaining[2];
			const auto largest_index = packed >> 30;

			std::array<float, 4> q{};
			for (auto i = 0u, j = 0u; i < q.size(); i++)
			{
				q[i] = i == largest_index ? std::sqrt(1.0f - std::min(remaining_length, 1.0f)) : remaining[j++];
			}

			tangent_frame frame{};
			frame.normal = {2.0f * (q[1] * q[3] + q[0] * q[2]), 2.0f * (q[1] * q[2] - q[0] * q[3]), 1.0f - 2.0f * (q[0] * q[0] + q[1] * q[1])};
			frame.tangent = {1.0f - 2.0f * (q[1] * q[1] + q[2] * q[2]), 2.0f * (q[2] * q[3] + q[0] * q[1]), 2.0f * (q[0] * q[2] - q[1] * q[3])};
			frame.binormal_sign = (packed >> 29) & 1 ? -1.0f : 1.0f;
			return frame;
		}

		std::uint32_t pack_unit_vec(const std::array<float, 3>& value, const std::uint32_t alpha)
		{
			const auto pack_component = [](const float component)
			{
				return static_cast<std::uint32_t>(std::floor((std::clamp(component, -1.0f, 1.0f) + 1.0f) * 0.5f * 1023.0f + 0.5f));
			};

			return pack_component(value[0]) | (pack_component(value[1]) << 10) | (pack_component(value[2]) << 20) | (alpha << 30);
		}

		bool convert_vertices(const XSurface& surface, const std::string& data, target::XSurface& result, utils::memory::allocator& allocator)
		{
			const auto* vertices = data_at<GfxPackedVertex>(data, surface.sharedVertDataOffset, surface.vertCount);
			if (!vertices)
			{
				return false;
			}

			const auto* colors = (surface.flags & SURF_FLAG_VERTCOL) ? data_at<std::uint32_t>(data, surface.sharedColorDataOffset, surface.vertCount) : nullptr;
			result.verts0.packedVerts0 = allocator.allocate_array<target::GfxPackedVertex>(surface.vertCount);
			result.unknown0 = allocator.allocate_array<target::UnknownXSurface0>(surface.vertCount);
			for (auto i = 0; i < surface.vertCount; i++)
			{
				const auto position = unpack_position(vertices[i].xyz, surface.surfBounds);
				const auto frame = unpack_tangent_frame(vertices[i].tangentFrame);

				auto& vertex = result.verts0.packedVerts0[i];
				std::memcpy(vertex.xyz, position.data(), sizeof(vertex.xyz));
				vertex.binormalSign = frame.binormal_sign;
				vertex.color.packed = colors ? colors[i] : 0xFFFFFFFF;
				vertex.texCoord.packed = vertices[i].texCoord;
				vertex.normal.packed = pack_unit_vec(frame.normal, 3);
				vertex.tangent.packed = pack_unit_vec(frame.tangent, frame.binormal_sign < 0.0f ? 3 : 0);

				std::memcpy(result.unknown0[i].xyz, vertex.xyz, sizeof(vertex.xyz));
				result.unknown0[i].normal.packed = vertex.normal.packed;
			}

			return true;
		}

		bool convert_indices(const XSurface& surface, const std::string& data, target::XSurface& result, utils::memory::allocator& allocator)
		{
			static_assert(sizeof(target::Face) == sizeof(Face));

			const auto* indices = data_at<Face>(data, surface.sharedIndexDataOffset, surface.triCount);
			if (!indices)
			{
				return false;
			}

			result.triIndices = allocator.allocate_array<target::Face>(surface.triCount);
			result.triIndices2 = allocator.allocate_array<target::Face>(surface.triCount);
			std::memcpy(result.triIndices, indices, surface.triCount * sizeof(Face));
			std::memcpy(result.triIndices2, indices, surface.triCount * sizeof(Face));
			return true;
		}

		void convert_rigid_vert_lists(const XSurface& surface, target::XSurface& result, utils::memory::allocator& allocator)
		{
			if (!surface.rigidVertLists || !surface.rigidVertListCount)
			{
				return;
			}

			result.rigidVertListCount = surface.rigidVertListCount;
			result.rigidVertLists = allocator.allocate_array<target::XRigidVertList>(surface.rigidVertListCount);
			for (auto i = 0; i < surface.rigidVertListCount; i++)
			{
				const auto& list = surface.rigidVertLists[i];
				auto& new_list = result.rigidVertLists[i];
				new_list.boneOffset = static_cast<unsigned short>(list.boneIndexOffset * 64);
				new_list.vertCount = list.vertCount;
				new_list.triOffset = list.triOffset;
				new_list.triCount = list.triCount;
			}
		}

		bool convert_blend_verts(const XSurface& surface, target::XSurface& result, utils::memory::allocator& allocator)
		{
			if (!surface.blendVerts || !surface.blendVertSize)
			{
				return true;
			}

			std::vector<unsigned short> blend_verts;
			const auto size = surface.blendVertSize / sizeof(unsigned short);
			auto offset = static_cast<std::size_t>(0);
			auto vertex = 0u;

			result.blendVertsTable = allocator.allocate_array<target::BlendVertsUnknown>(surface.vertCount);
			for (auto bone_count = 1u; bone_count <= 8; bone_count++)
			{
				const auto count = surface.blendVertCounts[bone_count - 1];
				if (count > std::numeric_limits<short>::max())
				{
					return false;
				}

				result.blendVertCounts[bone_count - 1] = static_cast<short>(count);
				for (auto i = 0; i < count; i++, vertex++, offset += bone_count * 2)
				{
					if (vertex >= surface.vertCount || offset + bone_count * 2 > size)
					{
						return false;
					}

					const auto* blend = surface.blendVerts + offset;
					auto& entry = result.blendVertsTable[vertex];
					entry.blendVertCountIndex = static_cast<unsigned short>(bone_count);
					entry.b[0] = blend[0];
					blend_verts.push_back(static_cast<unsigned short>(blend[0] * 64));
					for (auto bone = 1u; bone < bone_count; bone++)
					{
						entry.b[bone] = blend[bone * 2 - 1];
						entry.b[7 + bone] = blend[bone * 2];
						blend_verts.push_back(static_cast<unsigned short>(blend[bone * 2 - 1] * 64));
						blend_verts.push_back(blend[bone * 2]);
					}
				}
			}

			result.blendVerts = allocator.allocate_array<unsigned short>(blend_verts.size());
			std::ranges::copy(blend_verts, result.blendVerts);
			result.flags |= target::SURF_FLAG_SKINNED;
			return true;
		}

		void convert_lightmap_coords(const XSurface& surface, target::XSurface& result, utils::memory::allocator& allocator)
		{
			if (!(surface.flags & SURF_FLAG_LIGHTMAP_COORDS) || !surface.lmapCoords)
			{
				return;
			}

			result.lmapUnwrap = allocator.allocate_array<target::alignVertBufFloat16Vec2_t>(surface.vertCount);
			for (auto i = 0; i < surface.vertCount; i++)
			{
				const auto packed = surface.lmapCoords[i].packed;
				result.lmapUnwrap[i][0] = half_float::float_to_half(static_cast<float>(packed & 0xFFFF) / 65535.0f);
				result.lmapUnwrap[i][1] = half_float::float_to_half(static_cast<float>(packed >> 16) / 65535.0f);
			}

			result.flags |= target::SURF_FLAG_LIGHTMAP_COORDS;
		}

		bool convert_surface(const XSurface& surface, const std::string& data, target::XSurface& result, utils::memory::allocator& allocator)
		{
			result.vertCount = surface.vertCount;
			result.triCount = surface.triCount;
			if (!convert_vertices(surface, data, result, allocator) || !convert_indices(surface, data, result, allocator)
				|| !convert_blend_verts(surface, result, allocator))
			{
				return false;
			}

			convert_rigid_vert_lists(surface, result, allocator);
			convert_lightmap_coords(surface, result, allocator);
			std::memcpy(result.partBits, surface.partBits.array, sizeof(result.partBits));
			return true;
		}
	}

	bool dump(const XModelSurfs* asset, unsigned int vertex_lighting_index)
	{
		const auto source = read_surfaces(asset);
		if (!source)
		{
			ZONETOOL_ERROR("Cannot read the vertex data of xmodelsurfs \"%s\"", asset->name);
			return false;
		}

		utils::memory::allocator allocator;
		auto* result = allocator.allocate<target::XModelSurfs>();
		result->name = asset->name;
		result->numsurfs = asset->numsurfs;
		result->surfs = allocator.allocate_array<target::XSurface>(asset->numsurfs);
		std::memcpy(result->partBits, asset->partBits.array, sizeof(result->partBits));

		for (auto i = 0; i < asset->numsurfs; i++)
		{
			if (!convert_surface(source->surfs[i], source->data, result->surfs[i], allocator))
			{
				ZONETOOL_ERROR("Surface %d of xmodelsurfs \"%s\" does not fit its data", i, asset->name);
				return false;
			}

			result->surfs[i].vertexLightingIndex = vertex_lighting_index;
			vertex_lighting_index += asset->surfs[i].vertCount;
		}

		if (mark_dumped(ASSET_TYPE_XMODEL_SURFS, asset->name))
		{
			target::xsurface::dump(result);
		}

		return true;
	}
}
