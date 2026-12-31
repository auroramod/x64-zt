#include <std_include.hpp>

#include "../include.hpp"
#include "lightmap.hpp"

#include <DirectXTex.h>
#include <iw7/assets/gfximage.hpp>
#include <utils/string.hpp>

namespace zonetool::iw6::converter::iw7::lightmap
{
	namespace
	{
		namespace target = zonetool::iw7;

		using point = std::array<float, 2>;

		light_owner get_owner(const GfxWorld* asset, const ComWorld* lights, const GfxSurface& surface)
		{
			const auto index = surface.laf.fields.primaryLightEnvIndex;
			if (!lights || index >= lights->primaryLightEnvCount)
			{
				return light_owner::unknown;
			}

			const auto& env = lights->primaryLightEnvs[index];
			for (auto i = 0; i < env.numIndices; i++)
			{
				const auto light = env.primaryLightIndices[i];
				if (light > asset->lastSunPrimaryLightIndex)
				{
					return light_owner::local;
				}

				if (light)
				{
					return light_owner::sun;
				}
			}

			return light_owner::none;
		}

		float get_distance(const std::array<point, 3>& triangle, const point& position) // texels outside of the triangle
		{
			const auto area = (triangle[1][0] - triangle[0][0]) * (triangle[2][1] - triangle[0][1]) - (triangle[2][0] - triangle[0][0]) * (triangle[1][1] - triangle[0][1]);
			auto distance = std::numeric_limits<float>::lowest();
			for (auto i = 0u; i < triangle.size(); i++)
			{
				const auto& start = triangle[i];
				const auto& end = triangle[(i + 1) % triangle.size()];
				const auto x = end[0] - start[0];
				const auto y = end[1] - start[1];
				const auto length = std::sqrt(x * x + y * y);
				if (length > 0.0f)
				{
					const auto side = ((position[0] - start[0]) * y - (position[1] - start[1]) * x) / length;
					distance = std::max(distance, area < 0.0f ? -side : side);
				}
			}

			return distance;
		}

		void mark_triangle(std::vector<light_owner>& owners, const GfxImage* image, const std::array<point, 3>& triangle, const light_owner owner, const float border)
		{
			const auto [left, right] = std::minmax({triangle[0][0], triangle[1][0], triangle[2][0]});
			const auto [top, bottom] = std::minmax({triangle[0][1], triangle[1][1], triangle[2][1]});
			const auto first_x = std::max(0, static_cast<int>(std::floor(left - border - 0.5f)));
			const auto first_y = std::max(0, static_cast<int>(std::floor(top - border - 0.5f)));
			const auto last_x = std::min(image->width - 1, static_cast<int>(std::ceil(right + border - 0.5f)));
			const auto last_y = std::min(image->height - 1, static_cast<int>(std::ceil(bottom + border - 0.5f)));
			for (auto y = first_y; y <= last_y; y++)
			{
				for (auto x = first_x; x <= last_x; x++)
				{
					auto& texel = owners[static_cast<std::size_t>(y) * image->width + x];
					if (texel == light_owner::unknown && get_distance(triangle, {x + 0.5f, y + 0.5f}) <= border)
					{
						texel = owner;
					}
				}
			}
		}

		std::vector<light_owner> find_owners(const GfxWorld* asset, const ComWorld* lights, const int lightmap)
		{
			const auto* image = asset->draw.lightmaps[lightmap].primary;
			std::vector<light_owner> owners(static_cast<std::size_t>(image->width) * image->height, light_owner::unknown);
			for (const auto border : {0.0f, 2.0f}) // the filter reads the texels next to a chart
			{
				for (auto i = 0u; i < asset->surfaceCount; i++)
				{
					const auto& surface = asset->dpvs.surfaces[i];
					if (surface.laf.fields.lightmapIndex != lightmap)
					{
						continue;
					}

					const auto owner = get_owner(asset, lights, surface);
					for (auto j = 0; j < surface.tris.triCount; j++)
					{
						std::array<point, 3> triangle;
						for (auto k = 0u; k < triangle.size(); k++)
						{
							const auto index = asset->draw.indices[surface.tris.baseIndex + j * 3 + k];
							const auto& vertex = asset->draw.vd.vertices[surface.tris.firstVertex + index];
							triangle[k] = {vertex.lmapCoord[0] * image->width, vertex.lmapCoord[1] * image->height};
						}

						mark_triangle(owners, image, triangle, owner, border);
					}
				}
			}

			return owners;
		}

		void dump_image(const GfxImage* image, const std::string& name, const DXGI_FORMAT format, unsigned char* pixels, const std::size_t size)
		{
			target::GfxImage new_asset{};
			new_asset.name = name.data();
			new_asset.imageFormat = format;
			new_asset.flags = target::IMG_DISK_FLAG_NOPICMIP | target::IMG_DISK_FLAG_NOMIPMAPS | target::IMG_DISK_FLAG_NORMAL_OCCLUSON_GLOSS
				| target::IMG_DISK_FLAG_CLAMP_U | target::IMG_DISK_FLAG_CLAMP_V;
			new_asset.mapType = target::MAPTYPE_2D;
			new_asset.semantic = target::TS_FUNCTION;
			new_asset.category = target::IMG_CATEGORY_LIGHTMAP;
			new_asset.width = image->width;
			new_asset.height = image->height;
			new_asset.depth = 1;
			new_asset.numElements = 1;
			new_asset.levelCount = 1;
			new_asset.dataLen1 = static_cast<unsigned int>(size);
			new_asset.dataLen2 = static_cast<unsigned int>(size);
			new_asset.pixelData = pixels;
			target::gfx_image::dump(&new_asset);
		}

		std::vector<unsigned char> decode_visibility(const GfxImage* image)
		{
			const auto count = static_cast<std::size_t>(image->width) * image->height;
			const auto stride = image->imageFormat == DXGI_FORMAT_R8_UNORM ? 1u : image->imageFormat == DXGI_FORMAT_R8G8B8A8_UNORM ? 4u : 0u;
			if (stride && image->dataLen1 >= count * stride)
			{
				std::vector<unsigned char> visibility(count);
				for (std::size_t i = 0; i < count; i++)
				{
					visibility[i] = image->pixelData[i * stride];
				}

				return visibility;
			}

			DirectX::Image source{};
			source.width = image->width;
			source.height = image->height;
			source.format = static_cast<DXGI_FORMAT>(image->imageFormat);
			source.pixels = image->pixelData;

			DirectX::ScratchImage result;
			if (FAILED(DirectX::ComputePitch(source.format, source.width, source.height, source.rowPitch, source.slicePitch)) || image->dataLen1 < source.slicePitch
				|| FAILED(DirectX::Decompress(source, DXGI_FORMAT_R8_UNORM, result)) || result.GetPixelsSize() != count)
			{
				return {};
			}

			return {result.GetPixels(), result.GetPixels() + count};
		}

		void dump_primary(const GfxWorld* asset, const ComWorld* lights, const int lightmap)
		{
			const auto* image = asset->draw.lightmaps[lightmap].primary;
			const auto name = std::format("*lightmap{}_primary", lightmap);
			const auto visibility = decode_visibility(image);
			if (visibility.empty())
			{
				ZONETOOL_WARNING("Lightmap \"%s\" has format %d, its local lights stay dark", name.data(), image->imageFormat);
				return;
			}

			const auto owners = find_owners(asset, lights, lightmap);
			std::vector<unsigned char> pixels(visibility.size() * 2); // visibility of the sun, of the local light
			std::array<std::size_t, 4> texels{};
			for (std::size_t i = 0; i < visibility.size(); i++)
			{
				const auto owner = owners[i];
				texels[static_cast<std::size_t>(owner)]++;
				pixels[i * 2] = owner == light_owner::sun || owner == light_owner::unknown ? visibility[i] : 0;
				pixels[i * 2 + 1] = owner == light_owner::local ? visibility[i] : 0;
			}

			dump_image(image, name, DXGI_FORMAT_R8G8_UNORM, pixels.data(), pixels.size());
			ZONETOOL_INFO("Lightmap \"%s\": %zu sun texels, %zu local light texels, %zu without a light, %zu without a surface", name.data(),
				texels[static_cast<std::size_t>(light_owner::sun)], texels[static_cast<std::size_t>(light_owner::local)],
				texels[static_cast<std::size_t>(light_owner::none)], texels[static_cast<std::size_t>(light_owner::unknown)]);
		}
	}

	void dump(const GfxWorld* asset)
	{
		const ComWorld* lights{};
		db_enum_assets(ASSET_TYPE_COMWORLD, [&](void* header)
		{
			lights = static_cast<ComWorld*>(header);
		});

		for (auto i = 0; i < asset->draw.lightmapCount; i++)
		{
			if (asset->draw.lightmaps[i].primary)
			{
				dump_primary(asset, lights, i);
			}

			if (const auto* secondary = asset->draw.lightmaps[i].secondary)
			{
				dump_image(secondary, std::format("*lightmap{}_secondary", i), secondary->imageFormat, secondary->pixelData, secondary->dataLen1);
			}
		}
	}
}
