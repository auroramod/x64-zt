#include <std_include.hpp>
#include "xsurface.hpp"
#include "../xpak.hpp"
#include <utils/cryptography.hpp>

namespace zonetool::iw8
{
	namespace
	{
		std::mutex g_streamed_164_mutex;
		std::unordered_map<const XSurface*, std::vector<XSurface_164>> g_streamed_164_surfs;

		void read_shared(zone_reader& reader, XSurfaceShared*& field)
		{
			const auto shared = reader.read_single(field, 7);
			if (shared && !(shared->flags & XSURFACE_SHARED_STREAMED))
			{
				reader.read_array(shared->data.residentData, 15, shared->dataSize);
			}
		}

		template <typename SurfaceT>
		void read_subdiv_level_t(zone_reader& reader, XSurfaceSubdivLevel* level, const SurfaceT* surface)
		{
			reader.read_array(level->rigidVertLists, 3, surface->rigidVertListCount);
			reader.read_array(level->faceIndices, 3, 6 * level->faceCount);
			reader.read_array(level->regularPatchIndices, 3, 16 * level->regularPatchCount);
			reader.read_array(level->regularPatchFlags, 3, level->regularPatchCount);
			reader.read_array(level->facePoints, 3, level->facePointBufferSize / sizeof(unsigned int));
			reader.read_array(level->edgePoints, 3, 2 * level->edgePointCount);
			reader.read_array(level->vertexPoints, 3, level->vertexPointBufferSize / sizeof(unsigned int));
			reader.read_array(level->normals, 3, level->normalBufferSize / sizeof(unsigned int));
			reader.read_array(level->transitionPoints, 3, level->transitionPointCount);
			reader.read_array(level->regularPatchCones, 3, 8 * level->regularPatchCount);
		}

		template <typename SurfaceT>
		void read_subdiv_t(zone_reader& reader, SurfaceT* surface)
		{
			const auto subdiv = reader.read_single(surface->subdiv, 15);
			if (!subdiv)
			{
				return;
			}

			if (const auto levels = reader.read_array(subdiv->levels, 7, surface->subdivLevelCount))
			{
				for (auto i = 0; i < surface->subdivLevelCount; i++)
				{
					read_subdiv_level_t(reader, &levels[i], surface);
				}
			}
		}

		template <typename SurfaceT>
		void read_blend_shapes_t(zone_reader& reader, SurfaceT* surface)
		{
			if (const auto per_vert = reader.read_single(surface->blendShapesPerVert, 15))
			{
				reader.read_array(per_vert->perVertBlendShapeData, 7, per_vert->perVertBlendShapeDataSize / sizeof(unsigned __int64));
				reader.read_array(per_vert->surfBlendShapesData, 1, per_vert->surfBlendShapeCount);
			}

			if (const auto tangent_frame = reader.read_single(surface->blendShapesRecalcTangentFrameData, 15))
			{
				reader.read_array(tangent_frame->topologicalData, 1, tangent_frame->bufferSize / sizeof(unsigned short));
			}
		}

		template <typename SurfaceT>
		void read_surface(zone_reader& reader, SurfaceT* surface)
		{
			read_shared(reader, surface->shared);
			reader.read_array(surface->lmapCoords, 3, surface->vertCount);
			reader.read_array(surface->rigidVertLists, 1, surface->rigidVertListCount);
			reader.read_array(surface->blendVerts, 3, surface->blendVertSize / sizeof(unsigned short));
			read_subdiv_t(reader, surface);
			reader.read_array(surface->childBounds, 3, surface->rigidVertListCount);
			read_blend_shapes_t(reader, surface);
		}

		template <typename T>
		const T* data_at(const std::uint8_t* base, const std::size_t size, const std::uint32_t offset, const std::size_t count)
		{
			if (offset == 0xFFFFFFFFu || !count)
			{
				return nullptr;
			}
			const auto end = static_cast<std::size_t>(offset) + sizeof(T) * count;
			if (end > size)
			{
				return nullptr;
			}
			return reinterpret_cast<const T*>(base + offset);
		}

		template <typename T>
		std::uint32_t append_aligned(std::string& out, const T* data, const std::size_t count, const std::size_t align = 16)
		{
			const auto padded = (out.size() + align - 1) & ~(align - 1);
			out.resize(padded);
			const auto offset = static_cast<std::uint32_t>(out.size());
			out.append(reinterpret_cast<const char*>(data), sizeof(T) * count);
			return offset;
		}

		bool repack_shared_164(const std::uint8_t* src, const std::size_t src_size,
			const XSurface_164* raw_surfs, XSurface* dst_surfs, const std::size_t count, std::string& out)
		{
			out.clear();
			for (std::size_t i = 0; i < count; i++)
			{
				const auto& s = raw_surfs[i];
				auto& d = dst_surfs[i];
				d.sharedVertDataOffset = 0xFFFFFFFFu;
				d.sharedIndexDataOffset = 0xFFFFFFFFu;
				d.sharedTriClusterDataOffset = 0xFFFFFFFFu;
				d.sharedColorDataOffset = 0xFFFFFFFFu;
				d.sharedSecondUVDataOffset = 0xFFFFFFFFu;
				d.sharedNormalTransformDataOffset = 0xFFFFFFFFu;
				d.sharedTensionAccumTableOffset = 0xFFFFFFFFu;
				d.sharedTensionDataOffset = 0xFFFFFFFFu;

				const auto* indices = data_at<unsigned short>(src, src_size, s.sharedIndexDataOffset, 3u * s.triCount);
				const auto* xyz = data_at<unsigned __int64>(src, src_size, s.sharedXyzDataOffset, s.vertCount);
				const auto* self_vis = data_at<unsigned int>(src, src_size, s.sharedSelfVisibilityDataOffset, s.vertCount);
				const auto* tex_coord = data_at<unsigned int>(src, src_size, s.sharedTexCoordDataOffset, s.vertCount);
				const auto* tangent = data_at<unsigned int>(src, src_size, s.sharedTangentFrameDataOffset, s.vertCount);
				const auto cluster_count = (static_cast<std::size_t>(s.triCount) + 63u) / 64u;
				const auto* clusters = data_at<XSurfaceTriCluster>(src, src_size, s.sharedTriClusterDataOffset, cluster_count);
				if (!indices || !xyz || !self_vis || !tex_coord || !tangent)
				{
					return false;
				}

				const auto start_offset = (out.size() + 15u) & ~15ull;
				out.resize(start_offset);

				std::vector<unsigned short> double_indices(6u * s.triCount);
				std::memcpy(double_indices.data(), indices, sizeof(unsigned short) * 3u * s.triCount);
				d.sharedIndexDataOffset = append_aligned(out, double_indices.data(), double_indices.size());

				std::vector<GfxPackedVertex> verts(s.vertCount);
				for (auto v = 0u; v < s.vertCount; v++)
				{
					verts[v].xyz = xyz[v];
					verts[v].selfVisibility = self_vis[v];
					verts[v].texCoord = tex_coord[v];
					verts[v].tangentFrame = tangent[v];
				}
				d.sharedVertDataOffset = append_aligned(out, verts.data(), verts.size());

				if (const auto* colors = data_at<unsigned int>(src, src_size, s.sharedColorDataOffset, s.vertCount))
				{
					d.sharedColorDataOffset = append_aligned(out, colors, s.vertCount);
				}
				if (const auto* uv2 = data_at<unsigned int>(src, src_size, s.sharedSecondUVDataOffset, s.vertCount))
				{
					d.sharedSecondUVDataOffset = append_aligned(out, uv2, s.vertCount);
				}
				if (const auto* nrm = data_at<unsigned int>(src, src_size, s.sharedNormalTransformDataOffset, s.vertCount))
				{
					d.sharedNormalTransformDataOffset = append_aligned(out, nrm, s.vertCount);
				}
				if (clusters)
				{
					d.sharedTriClusterDataOffset = append_aligned(out, clusters, cluster_count);
				}

				const auto* surf_bytes = reinterpret_cast<const std::uint8_t*>(out.data() + d.sharedIndexDataOffset);
				d.hash = utils::cryptography::crc32::compute(surf_bytes, out.size() - d.sharedIndexDataOffset);
				out.resize((out.size() + 15u) & ~15ull);
			}

			return true;
		}

		void copy_surface_164_meta(const XSurface_164& s, XSurface& d)
		{
			d.flags = s.flags;
			d.vertCount = s.vertCount;
			d.triCount = s.triCount;
			d.blendShapeTargetCount = s.blendShapeTargetCount;
			d.rigidVertListCount = s.rigidVertListCount;
			d.subdivLevelCount = s.subdivLevelCount;
			d.ugbID = s.ugbID;
			d.hash = s.hash;
			std::memcpy(d.blendVertCounts, s.blendVertCounts, sizeof(d.blendVertCounts));
			d.blendVertSize = s.blendVertSize;
			d.sharedVertDataOffset = 0xFFFFFFFFu;
			d.sharedIndexDataOffset = 0xFFFFFFFFu;
			d.sharedTriClusterDataOffset = 0xFFFFFFFFu;
			d.sharedColorDataOffset = 0xFFFFFFFFu;
			d.sharedSecondUVDataOffset = 0xFFFFFFFFu;
			d.sharedNormalTransformDataOffset = 0xFFFFFFFFu;
			d.sharedTensionAccumTableOffset = 0xFFFFFFFFu;
			d.sharedTensionDataOffset = 0xFFFFFFFFu;
			d.shared = s.shared;
			d.lmapCoords = s.lmapCoords;
			d.rigidVertLists = s.rigidVertLists;
			d.blendVerts = s.blendVerts;
			d.subdiv = s.subdiv;
			d.partBits = s.partBits;
			d.surfBounds = s.surfBounds;
			d.childBounds = s.childBounds;
			d.blendShapesPerVert = s.blendShapesPerVert;
			d.blendShapesRecalcTangentFrameData = s.blendShapesRecalcTangentFrameData;
		}
	}

	void xmodel_surfs::read(zone_reader& reader, XModelSurfs* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);

		if (is_loading_164())
		{
			auto* raw_surfs = reinterpret_cast<XSurface_164*>(asset->surfs);
			const auto read_inline = reader.read_array(raw_surfs, 15, asset->numsurfs) != nullptr;
			if (read_inline)
			{
				for (auto i = 0; i < asset->numsurfs; i++)
				{
					read_surface(reader, &raw_surfs[i]);
				}
			}

			read_shared(reader, asset->shared);
			reader.pop_stream();

			if (read_inline)
			{
				auto* conv = reader.allocate<XSurface>(asset->numsurfs);
				for (auto i = 0; i < asset->numsurfs; i++)
				{
					copy_surface_164_meta(raw_surfs[i], conv[i]);
				}

				if (asset->shared && !(asset->shared->flags & XSURFACE_SHARED_STREAMED) && asset->shared->data.residentData)
				{
					std::string repacked;
					if (repack_shared_164(reinterpret_cast<const std::uint8_t*>(asset->shared->data.residentData),
						asset->shared->dataSize, raw_surfs, conv, asset->numsurfs, repacked))
					{
						auto* buf = reader.allocate<char>(repacked.size());
						std::memcpy(buf, repacked.data(), repacked.size());
						asset->shared->data.residentData = buf;
						asset->shared->dataSize = static_cast<unsigned int>(repacked.size());
					}
				}
				else if (asset->shared && (asset->shared->flags & XSURFACE_SHARED_STREAMED))
				{
					std::scoped_lock lock(g_streamed_164_mutex);
					g_streamed_164_surfs[conv] = std::vector<XSurface_164>(raw_surfs, raw_surfs + asset->numsurfs);
				}

				register_converted_164(raw_surfs, conv);
				asset->surfs = conv;
			}
			else if (raw_surfs)
			{
				asset->surfs = static_cast<XSurface*>(find_converted_164(raw_surfs));
			}
			return;
		}

		if (const auto surfaces = reader.read_array(asset->surfs, 15, asset->numsurfs))
		{
			for (auto i = 0; i < asset->numsurfs; i++)
			{
				read_surface(reader, &surfaces[i]);
			}
		}

		read_shared(reader, asset->shared);
		reader.pop_stream();
	}

	namespace
	{
		template <typename T>
		void write_array(zone_buffer* buf, const T* source, T*& target, const std::size_t count, const std::uint32_t alignment)
		{
			if (!source)
			{
				return;
			}

			if (const auto written = buf->find_sub_buffer(source))
			{
				target = written;
				return;
			}

			buf->align(alignment);
			buf->insert_sub_buffer(source, count);
			buf->write(source, count);
			buf->clear_pointer(&target);
		}

		bool shared_resident(const XSurfaceShared* shared)
		{
			return !(shared->flags & XSURFACE_SHARED_STREAMED);
		}

		void write_shared(zone_buffer* buf, XSurfaceShared* source, XSurfaceShared*& target)
		{
			if (!source)
			{
				return;
			}

			if (const auto written = buf->find_sub_buffer(source))
			{
				target = written;
				return;
			}

			buf->align(7);
			buf->insert_sub_buffer(source, 1);
			auto* shared = buf->write(source);
			if (shared_resident(source))
			{
				write_array(buf, source->data.residentData, shared->data.residentData, source->dataSize, 15);
			}
			buf->clear_pointer(&target);
		}

		void write_subdiv_level(zone_buffer* buf, const XSurfaceSubdivLevel* source, XSurfaceSubdivLevel* level, const XSurface* surface)
		{
			write_array(buf, source->rigidVertLists, level->rigidVertLists, surface->rigidVertListCount, 3);
			write_array(buf, source->faceIndices, level->faceIndices, 6 * source->faceCount, 3);
			write_array(buf, source->regularPatchIndices, level->regularPatchIndices, 16 * source->regularPatchCount, 3);
			write_array(buf, source->regularPatchFlags, level->regularPatchFlags, source->regularPatchCount, 3);
			write_array(buf, source->facePoints, level->facePoints, source->facePointBufferSize / sizeof(unsigned int), 3);
			write_array(buf, source->edgePoints, level->edgePoints, 2 * source->edgePointCount, 3);
			write_array(buf, source->vertexPoints, level->vertexPoints, source->vertexPointBufferSize / sizeof(unsigned int), 3);
			write_array(buf, source->normals, level->normals, source->normalBufferSize / sizeof(unsigned int), 3);
			write_array(buf, source->transitionPoints, level->transitionPoints, source->transitionPointCount, 3);
			write_array(buf, source->regularPatchCones, level->regularPatchCones, 8 * source->regularPatchCount, 3);
		}

		void write_subdiv(zone_buffer* buf, const XSurface* source, XSurface* surface)
		{
			if (!source->subdiv)
			{
				return;
			}

			buf->align(15);
			auto* subdiv = buf->write(source->subdiv);
			if (source->subdiv->levels)
			{
				buf->align(7);
				auto* levels = buf->write(source->subdiv->levels, source->subdivLevelCount);
				for (auto i = 0; i < source->subdivLevelCount; i++)
				{
					write_subdiv_level(buf, &source->subdiv->levels[i], &levels[i], source);
				}
				buf->clear_pointer(&subdiv->levels);
			}
			buf->clear_pointer(&surface->subdiv);
		}

		void write_blend_shapes(zone_buffer* buf, const XSurface* source, XSurface* surface)
		{
			if (auto* per_vert = source->blendShapesPerVert)
			{
				buf->align(15);
				auto* dest = buf->write(per_vert);
				write_array(buf, per_vert->perVertBlendShapeData, dest->perVertBlendShapeData, per_vert->perVertBlendShapeDataSize / sizeof(unsigned __int64), 7);
				write_array(buf, per_vert->surfBlendShapesData, dest->surfBlendShapesData, per_vert->surfBlendShapeCount, 1);
				buf->clear_pointer(&surface->blendShapesPerVert);
			}

			if (auto* tangent_frame = source->blendShapesRecalcTangentFrameData)
			{
				buf->align(15);
				auto* dest = buf->write(tangent_frame);
				write_array(buf, tangent_frame->topologicalData, dest->topologicalData, tangent_frame->bufferSize / sizeof(unsigned short), 1);
				buf->clear_pointer(&surface->blendShapesRecalcTangentFrameData);
			}
		}

		void write_surface(zone_buffer* buf, const XSurface* source, XSurface* surface)
		{
			write_shared(buf, source->shared, surface->shared);
			write_array(buf, source->lmapCoords, surface->lmapCoords, source->vertCount, 3);
			write_array(buf, source->rigidVertLists, surface->rigidVertLists, source->rigidVertListCount, 1);
			write_array(buf, source->blendVerts, surface->blendVerts, source->blendVertSize / sizeof(unsigned short), 3);
			write_subdiv(buf, source, surface);
			write_array(buf, source->childBounds, surface->childBounds, source->rigidVertListCount, 3);
			write_blend_shapes(buf, source, surface);
		}

		void parse_shared(assetmanager::reader& read, XSurfaceShared*& shared)
		{
			if ((shared = read.read_single<XSurfaceShared>()) && shared_resident(shared))
			{
				shared->data.residentData = read.read_array<char>();
			}
		}

		void dump_shared(assetmanager::dumper& dump, const XSurfaceShared* shared)
		{
			dump.dump_single(shared);
			if (shared && shared_resident(shared))
			{
				dump.dump_array(shared->data.residentData, shared->dataSize);
			}
		}

		void parse_surface(assetmanager::reader& read, XSurface* surface)
		{
			parse_shared(read, surface->shared);
			surface->lmapCoords = read.read_array<PackedLmapCoords>();
			surface->rigidVertLists = read.read_array<XRigidVertList>();
			surface->blendVerts = read.read_array<unsigned short>();

			if ((surface->subdiv = read.read_single<XSurfaceSubdivInfo>()))
			{
				if ((surface->subdiv->levels = read.read_array<XSurfaceSubdivLevel>()))
				{
					for (auto i = 0; i < surface->subdivLevelCount; i++)
					{
						auto* level = &surface->subdiv->levels[i];
						level->rigidVertLists = read.read_array<XSubdivRigidVertList>();
						level->faceIndices = read.read_array<unsigned short>();
						level->regularPatchIndices = read.read_array<unsigned short>();
						level->regularPatchFlags = read.read_array<unsigned int>();
						level->facePoints = read.read_array<unsigned int>();
						level->edgePoints = read.read_array<unsigned int>();
						level->vertexPoints = read.read_array<unsigned int>();
						level->normals = read.read_array<unsigned int>();
						level->transitionPoints = read.read_array<unsigned int>();
						level->regularPatchCones = read.read_array<float>();
					}
				}
			}

			surface->childBounds = read.read_array<Bounds>();

			if ((surface->blendShapesPerVert = read.read_single<BlendShapesPerVert>()))
			{
				surface->blendShapesPerVert->perVertBlendShapeData = read.read_array<unsigned __int64>();
				surface->blendShapesPerVert->surfBlendShapesData = read.read_array<unsigned short>();
			}

			if ((surface->blendShapesRecalcTangentFrameData = read.read_single<BlendShapesRecalcTangentFrameData>()))
			{
				surface->blendShapesRecalcTangentFrameData->topologicalData = read.read_array<unsigned short>();
			}
		}

		void dump_surface(assetmanager::dumper& dump, const XSurface* surface)
		{
			dump_shared(dump, surface->shared);
			dump.dump_array(surface->lmapCoords, surface->vertCount);
			dump.dump_array(surface->rigidVertLists, surface->rigidVertListCount);
			dump.dump_array(surface->blendVerts, surface->blendVertSize / sizeof(unsigned short));

			dump.dump_single(surface->subdiv);
			if (surface->subdiv)
			{
				dump.dump_array(surface->subdiv->levels, surface->subdivLevelCount);
				if (surface->subdiv->levels)
				{
					for (auto i = 0; i < surface->subdivLevelCount; i++)
					{
						const auto* level = &surface->subdiv->levels[i];
						dump.dump_array(level->rigidVertLists, surface->rigidVertListCount);
						dump.dump_array(level->faceIndices, 6 * level->faceCount);
						dump.dump_array(level->regularPatchIndices, 16 * level->regularPatchCount);
						dump.dump_array(level->regularPatchFlags, level->regularPatchCount);
						dump.dump_array(level->facePoints, level->facePointBufferSize / sizeof(unsigned int));
						dump.dump_array(level->edgePoints, 2 * level->edgePointCount);
						dump.dump_array(level->vertexPoints, level->vertexPointBufferSize / sizeof(unsigned int));
						dump.dump_array(level->normals, level->normalBufferSize / sizeof(unsigned int));
						dump.dump_array(level->transitionPoints, level->transitionPointCount);
						dump.dump_array(level->regularPatchCones, 8 * level->regularPatchCount);
					}
				}
			}

			dump.dump_array(surface->childBounds, surface->rigidVertListCount);

			dump.dump_single(surface->blendShapesPerVert);
			if (const auto* per_vert = surface->blendShapesPerVert)
			{
				dump.dump_array(per_vert->perVertBlendShapeData, per_vert->perVertBlendShapeDataSize / sizeof(unsigned __int64));
				dump.dump_array(per_vert->surfBlendShapesData, per_vert->surfBlendShapeCount);
			}

			dump.dump_single(surface->blendShapesRecalcTangentFrameData);
			if (const auto* tangent_frame = surface->blendShapesRecalcTangentFrameData)
			{
				dump.dump_array(tangent_frame->topologicalData, tangent_frame->bufferSize / sizeof(unsigned short));
			}
		}
	}

	XModelSurfs* xmodel_surfs::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("xsurface\\"s + name + ".xsb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing xmodelsurfs \"%s\"...", name.data());

		auto* asset = read.read_single<XModelSurfs>();
		asset->name = read.read_string();

		if ((asset->surfs = read.read_array<XSurface>()))
		{
			for (auto i = 0; i < asset->numsurfs; i++)
			{
				parse_surface(read, &asset->surfs[i]);
			}
		}

		parse_shared(read, asset->shared);
		read.close();
		return asset;
	}

	void xmodel_surfs::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<XModelSurfs>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void xmodel_surfs::prepare(zone_buffer* buf, zone_memory* mem)
	{
	}

	void xmodel_surfs::load_depending(zone_base* zone)
	{
	}

	std::string xmodel_surfs::name()
	{
		return this->name_;
	}

	std::int32_t xmodel_surfs::type()
	{
		return ASSET_TYPE_XMODEL_SURFS;
	}

	void xmodel_surfs::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());

		if (data->surfs)
		{
			buf->align(15);
			auto* surfaces = buf->write(data->surfs, data->numsurfs);
			for (auto i = 0; i < data->numsurfs; i++)
			{
				write_surface(buf, &data->surfs[i], &surfaces[i]);
			}
			buf->clear_pointer(&dest->surfs);
		}

		write_shared(buf, data->shared, dest->shared);
		buf->pop_stream();
	}

	std::optional<xmodel_surfs_164_resident> xmodel_surfs::read_streamed_164(const XModelSurfs* asset)
	{
		std::vector<XSurface_164> raw_164;
		{
			std::scoped_lock lock(g_streamed_164_mutex);
			if (const auto it = g_streamed_164_surfs.find(asset->surfs); it != g_streamed_164_surfs.end())
			{
				raw_164 = it->second;
			}
		}

		if (raw_164.empty() || !asset->shared || shared_resident(asset->shared) || !asset->xpakEntry.key)
		{
			return {};
		}

		const auto streamed = xpak::read(asset->xpakEntry.key, asset->shared->dataSize);
		if (!streamed || streamed->empty())
		{
			return {};
		}

		xmodel_surfs_164_resident result;
		result.surfs.assign(asset->surfs, asset->surfs + asset->numsurfs);
		if (!repack_shared_164(reinterpret_cast<const std::uint8_t*>(streamed->data()), streamed->size(),
			raw_164.data(), result.surfs.data(), asset->numsurfs, result.data))
		{
			return {};
		}

		return result;
	}

	void xmodel_surfs::dump(XModelSurfs* asset)
	{
		XSurfaceShared repacked_shared{};
		XModelSurfs repacked_asset{};
		auto repacked = read_streamed_164(asset);
		if (repacked)
		{
			repacked_shared = *asset->shared;
			repacked_shared.data.residentData = repacked->data.data();
			repacked_shared.dataSize = static_cast<unsigned int>(repacked->data.size());
			repacked_shared.flags = static_cast<XSurfaceSharedFlags>(repacked_shared.flags & ~XSURFACE_SHARED_STREAMED);
			for (auto& surf : repacked->surfs)
			{
				surf.shared = &repacked_shared;
			}
			repacked_asset = *asset;
			repacked_asset.surfs = repacked->surfs.data();
			repacked_asset.shared = &repacked_shared;
			repacked_asset.xpakEntry = {};
			asset = &repacked_asset;
		}

		assetmanager::dumper dump;
		if (!dump.open("xsurface\\"s + asset->name + ".xsb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);

		dump.dump_array(asset->surfs, asset->numsurfs);
		if (asset->surfs)
		{
			for (auto i = 0; i < asset->numsurfs; i++)
			{
				dump_surface(dump, &asset->surfs[i]);
			}
		}

		dump_shared(dump, asset->shared);
		dump.close();
	}
}
