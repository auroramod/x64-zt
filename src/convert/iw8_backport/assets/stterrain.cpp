#include <std_include.hpp>
#include "../include.hpp"
#include "stterrain.hpp"

#include <iw8/xpak.hpp>

#include <deque>

namespace zonetool::iw8::converter::backport::stterrain
{
	namespace
	{
		std::size_t align_up(const std::size_t value, const std::size_t alignment)
		{
			return (value + alignment - 1) & ~(alignment - 1);
		}

		struct unpacked_stream
		{
			std::string data;
			std::size_t offset{};
			bool valid{};
		};

		void remove_streamkey_rows(const char* name)
		{
			if (!name)
			{
				return;
			}

			remove_csv_row("streamkey", name);
			remove_csv_row("streamkey", ","s + name);
		}
	}

	void dump(StTerrain* asset)
	{
		if (!asset || !asset->surfaces || !asset->surfaceCount)
		{
			zonetool::iw8::st_terrain::dump(asset);
			return;
		}

		auto converted = *asset;
		std::vector<StDiskTerrainSurface> surfaces(asset->surfaces, asset->surfaces + asset->surfaceCount);
		converted.surfaces = surfaces.data();

		std::vector<std::vector<StTerrainGridLevel>> surface_levels(surfaces.size());
		std::vector<std::vector<StTerrainNode>> all_nodes;
		std::deque<std::string> owned_buffers;
		std::unordered_map<const StreamKey*, unpacked_stream> mesh_streams;

		std::size_t total_nodes = 0;
		for (const auto& surface : surfaces)
		{
			if (surface.grid.levels)
			{
				for (auto l = 0u; l < surface.grid.numLevels; ++l)
				{
					total_nodes += 1;
				}
			}
		}
		all_nodes.reserve(total_nodes);

		std::size_t unpacked_nodes = 0;
		std::size_t unpacked_clutter = 0;

		for (std::size_t si = 0; si < surfaces.size(); ++si)
		{
			auto& surface = surfaces[si];
			if (surface.grid.levels && surface.grid.numLevels)
			{
				surface_levels[si].assign(surface.grid.levels, surface.grid.levels + surface.grid.numLevels);
				surface.grid.levels = surface_levels[si].data();

				std::vector<const StreamKey*> surface_keys;
				for (auto& level : surface_levels[si])
				{
					const auto count = static_cast<std::size_t>(level.width) * level.height;
					if (!level.nodes || !count)
					{
						continue;
					}

					auto& nodes = all_nodes.emplace_back(level.nodes, level.nodes + count);
					level.nodes = nodes.data();

					for (auto& node : nodes)
					{
						auto& mesh = node.mesh;
						const auto* sk = mesh.streamKey;
						if (!sk || (sk->flags & STREAM_KEY_RESIDENT) || !sk->xpakInfo.key || !sk->dataSize)
						{
							continue;
						}

						auto [it, inserted] = mesh_streams.try_emplace(sk);
						auto& stream = it->second;
						if (inserted)
						{
							surface_keys.emplace_back(sk);
							if (auto data = xpak::read(sk->xpakInfo.key, sk->dataSize))
							{
								stream.data = std::move(*data);
								stream.valid = stream.data.size() >= sk->dataSize;
							}
						}

						if (!stream.valid)
						{
							continue;
						}

						auto off = align_up(stream.offset, 64);
						const bool gpu_gen = (mesh.flags & ST_MESH_GPU_GENERATE) != 0;
						const std::size_t idx_bytes = gpu_gen ? 0 : static_cast<std::size_t>(mesh.triCount) * 3 * sizeof(unsigned short);
						const std::size_t vd0_bytes = static_cast<std::size_t>(mesh.vertexCount) * (gpu_gen ? 4 : 8);
						const std::size_t lm_bytes = (mesh.flags & ST_MESH_LAYER_MASK) && mesh.triCount > mesh.cutoutTriCount
							? static_cast<std::size_t>(mesh.triCount - mesh.cutoutTriCount) * 4
							: 0;

						const auto end_off = off + align_up(idx_bytes, 16) + align_up(vd0_bytes, 16) + align_up(lm_bytes, 16);
						if (end_off > stream.data.size())
						{
							ZONETOOL_WARNING("StTerrain \"%s\" streamkey \"%s\" out of bounds (%zu > %zu)",
								asset->name, sk->name ? sk->name : "<null>", end_off, stream.data.size());
							stream.valid = false;
							continue;
						}

						if (idx_bytes)
						{
							mesh.indices = reinterpret_cast<unsigned short*>(stream.data.data() + off);
							off += align_up(idx_bytes, 16);
						}
						if (vd0_bytes)
						{
							mesh.vd0.data = stream.data.data() + off;
							off += align_up(vd0_bytes, 16);
						}
						if (lm_bytes)
						{
							mesh.layerMask.data = stream.data.data() + off;
							off += align_up(lm_bytes, 16);
						}

						stream.offset = off;
						mesh.streamKey = nullptr;
						mesh.flags = static_cast<unsigned char>(mesh.flags | ST_MESH_RENDERABLE);
						++unpacked_nodes;
					}
				}

				for (const auto* sk : surface_keys)
				{
					const auto& stream = mesh_streams.at(sk);
					if (stream.valid)
					{
						const auto final_off = stream.offset;
						if (final_off != sk->dataSize)
						{
							ZONETOOL_WARNING("StTerrain \"%s\" streamkey \"%s\" size mismatch (%zu != %u)",
								asset->name, sk->name ? sk->name : "<null>", final_off, sk->dataSize);
						}
						remove_streamkey_rows(sk->name);
					}
				}
			}

			auto& clutter = surface.clutterSampleBitmask;
			if (!clutter.bitmask && clutter.streamKey && !(clutter.streamKey->flags & STREAM_KEY_RESIDENT) &&
				clutter.streamKey->xpakInfo.key && clutter.wordCount && surface.clutterTileCount)
			{
				const auto* sk = clutter.streamKey;
				const auto addr_bytes = static_cast<std::size_t>(surface.clutterTileCount) * sizeof(unsigned int);
				const auto sparse_bytes = static_cast<std::size_t>(clutter.wordCount) * sizeof(unsigned int);
				if (auto data = xpak::read(sk->xpakInfo.key, sk->dataSize); data && data->size() >= addr_bytes + sparse_bytes)
				{
					const auto* addrs = reinterpret_cast<const unsigned int*>(data->data());
					const auto* sparse_ptr = data->data() + addr_bytes;
					auto& dense = owned_buffers.emplace_back(static_cast<std::size_t>(surface.clutterTileCount) * 64 * sizeof(unsigned int), '\0');
					for (auto t = 0u; t < surface.clutterTileCount; ++t)
					{
						const auto byte_off = addrs[t];
						if (byte_off != 0xFFFFFFFFu && static_cast<std::size_t>(byte_off) + 256 <= sparse_bytes)
						{
							std::memcpy(dense.data() + static_cast<std::size_t>(t) * 256, sparse_ptr + byte_off, 256);
						}
					}
					clutter.wordCount = surface.clutterTileCount * 64;
					clutter.bitmask = reinterpret_cast<unsigned int*>(dense.data());
					clutter.streamKey = nullptr;
					remove_streamkey_rows(sk->name);
					++unpacked_clutter;
				}
				else
				{
					ZONETOOL_WARNING("StTerrain \"%s\" clutter streamkey \"%s\" size mismatch",
						asset->name, sk->name ? sk->name : "<null>");
				}
			}
		}

		if (unpacked_nodes || unpacked_clutter)
		{
			ZONETOOL_INFO("StTerrain \"%s\": unpacked %zu terrain meshes and %zu clutter bitmasks into resident data",
				asset->name, unpacked_nodes, unpacked_clutter);
		}

		zonetool::iw8::st_terrain::dump(&converted);
	}
}
