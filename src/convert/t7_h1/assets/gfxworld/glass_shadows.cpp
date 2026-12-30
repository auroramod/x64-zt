#include <std_include.hpp>
#include "glass_shadows.hpp"
#include "../glass.hpp"

#include <t7_iw7/assets/probe_lighting.hpp>
#include <t7_iw7/map_common.hpp>

#include <DirectXPackedVector.h>

namespace zonetool::t7::converter::h1::gfxworld::glass_shadows
{
	namespace
	{
		class shadow_tree // the baked sun shadows of BO3
		{
		public:
			explicit shadow_tree(const GfxMultiResSST& source)
				: config_(source.config)
			{
				const auto data = iw7::probe_lighting::read_stream_buffer(&source.shadowTree->elements, "sun shadow tree");
				this->words_.resize(data.size() / sizeof(std::uint32_t));
				std::memcpy(this->words_.data(), data.data(), this->words_.size() * sizeof(std::uint32_t));
			}

			point get_pin(const point& position) const // the last axis goes away from the sun
			{
				const auto& matrix = this->config_.uniformMip.wldToPinTransform;
				point pin{};
				for (auto axis = 0; axis < 3; axis++)
				{
					pin[axis] = position[0] * matrix[0][axis] + position[1] * matrix[1][axis] + position[2] * matrix[2][axis] + matrix[3][axis];
				}

				return pin;
			}

			float get_depth(const point& pin) const // of the first surface that the sun hits
			{
				constexpr auto roots_per_tile = 8.0f;
				const auto& mip = this->config_.uniformMip;
				const auto get_tile = [&](const float value, const float tiles)
				{
					return std::clamp(value / (mip.inchesPerTexel * 128.0f) + tiles * 0.5f, 0.0f, tiles - 0.0078125f);
				};
				const auto tile_x = get_tile(pin[0], mip.dimensionInTiles[0]);
				const auto tile_y = get_tile(-pin[1], mip.dimensionInTiles[1]);
				auto node = this->config_.rootOffsets[0] + static_cast<std::uint32_t>(std::floor(tile_y * roots_per_tile) * mip.dimensionInTiles[0] * roots_per_tile + std::floor(tile_x * roots_per_tile));
				auto data = this->words_.at(node);
				if (data & 0x40000000)
				{
					return std::bit_cast<float>(data << 2);
				}

				node += data & 0x01FFFFFF;
				const auto get_texel = [&](const float tile)
				{
					const auto cells = tile * static_cast<float>(data >> 25);
					return static_cast<std::uint32_t>((cells - std::floor(cells)) * 128.0f);
				};
				const auto x = get_texel(tile_x);
				const auto y = get_texel(tile_y);
				data = this->words_.at(node);
				for (auto level = 0u; level < 5 && !(data & 0xC0000000); level++)
				{
					const auto right = x >> (6 - level) & 1;
					const auto lower = y >> (6 - level) & 1;
					if (level < 2)
					{
						const auto row = lower ? data : this->words_.at(node + 1);
						node += (right ? row >> 13 : row) & 0x1FFF;
					}
					else
					{
						node += (data | 0x40000000) >> ((right | lower << 1) * 10) & 0x3FF;
					}

					data = this->words_.at(node);
				}

				if (data & 0xC0000000)
				{
					const auto slope = data & 0x80000000 ? this->words_.at(node + 1) : 0u;
					return std::bit_cast<float>(data << 2) + pin[0] * DirectX::PackedVector::XMConvertHalfToFloat(static_cast<std::uint16_t>(slope >> 16))
						+ pin[1] * DirectX::PackedVector::XMConvertHalfToFloat(static_cast<std::uint16_t>(slope));
				}

				const auto column = x & 3;
				const auto row = y & 3;
				const auto share = data & 0x20000000
					? static_cast<float>(this->words_.at(node + 1 + row) >> (column * 8) & 0xFF) / 255.0f
					: static_cast<float>(this->words_.at(node + 1 + row * 2 + (column >> 1)) >> ((column & 1) * 16) & 0xFFFF) / 65535.0f;
				return (static_cast<float>(data >> 15 & 0x3FFF) / 16383.0f + share * static_cast<float>(data & 0x7FFF) / 32767.0f) * mip.spanInInches;
			}

			float get_texel_size() const
			{
				return this->config_.uniformMip.inchesPerTexel;
			}

		private:
			GfxConfig_SSTMultiRes config_;
			std::vector<std::uint32_t> words_;
		};

		struct pane_shadow
		{
			Material material; // not drawn
			std::string name;
			std::vector<point> corners;
			point normal;
		};

		const GfxWorld* current_world{};
		std::vector<std::unique_ptr<pane_shadow>> shadows;

		float dot(const point& a, const point& b)
		{
			return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
		}

		point subtract(const point& a, const point& b)
		{
			return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
		}

		point cross(const point& a, const point& b)
		{
			return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
		}

		std::vector<point> get_corners(const Glass& pane)
		{
			std::vector<point> corners;
			for (const auto& vert : std::span(pane.verts, pane.vertCount))
			{
				auto& corner = corners.emplace_back();
				for (auto axis = 0; axis < 3; axis++)
				{
					corner[axis] = pane.center[axis] + pane.axis[0][axis] * vert[0] + pane.axis[1][axis] * vert[1];
				}
			}

			return corners;
		}

		bool casts_shadow(const shadow_tree& tree, const std::vector<point>& corners)
		{
			constexpr auto steps = 8;
			const auto tolerance = tree.get_texel_size() * 4.0f;
			auto hits = 0, passes = 0;
			for (std::size_t i = 2; i < corners.size(); i++)
			{
				for (auto a = 1; a < steps; a++)
				{
					for (auto b = 1; a + b < steps; b++)
					{
						point position{};
						for (auto axis = 0; axis < 3; axis++)
						{
							position[axis] = (corners[0][axis] * static_cast<float>(steps - a - b) + corners[i - 1][axis] * static_cast<float>(a) + corners[i][axis] * static_cast<float>(b)) / steps;
						}

						const auto pin = tree.get_pin(position);
						const auto behind = tree.get_depth(pin) - pin[2];
						hits += std::abs(behind) <= tolerance;
						passes += behind > tolerance;
					}
				}
			}

			return hits > passes;
		}

		void find_shadows(const map_source& source)
		{
			if (current_world == source.gfx_world)
			{
				return;
			}

			current_world = source.gfx_world;
			shadows.clear();
			const auto* world = source.gfx_world;
			if (!world || !world->sunVolumeCount || !source.glasses || !source.glasses->glassCount)
			{
				return;
			}

			const auto& baked = world->sunVolumes[iw7::map::main_sun_volume(world)].multiResSST[iw7::map::lighting_state()];
			if (!baked.shadowTree || baked.config.uniformMip.spanInInches <= 0.0f)
			{
				return;
			}

			try
			{
				const shadow_tree tree(baked);
				for (const auto& pane : std::span(source.glasses->glasses, source.glasses->glassCount))
				{
					if (!pane.def || !pane.def->material || !pane.verts || pane.vertCount < 3)
					{
						continue;
					}

					auto corners = get_corners(pane);
					if (!casts_shadow(tree, corners))
					{
						continue;
					}

					auto shadow = std::make_unique<pane_shadow>();
					shadow->material = *pane.def->material;
					shadow->name = std::string(pane.def->material->name) + "_shadow";
					shadow->material.info.name = shadow->name.data();
					shadow->material.info.gameFlags |= MATERIAL_GAMEFLAG_CASTS_SHADOW;
					shadow->material.cameraRegion = CAMERA_REGION_NOT_DRAWN;
					shadow->normal = cross(subtract(corners[1], corners[0]), subtract(corners[2], corners[0]));
					shadow->corners = std::move(corners);
					shadows.emplace_back(std::move(shadow));
				}
			}
			catch (const std::exception& e)
			{
				ZONETOOL_WARNING("glass: the sun shadows of BO3 are not readable, no pane casts one: %s", e.what());
				shadows.clear();
				return;
			}

			ZONETOOL_INFO("glass: %zu of %u panes cast a shadow of the sun in BO3", shadows.size(), static_cast<unsigned int>(source.glasses->glassCount));
		}
	}

	void add_surfaces(world_build& build)
	{
		find_shadows(build.source);
		for (const auto& shadow : shadows)
		{
			constexpr float uv[2]{};
			const auto size = std::sqrt(dot(shadow->normal, shadow->normal));
			if (size <= 0.0f)
			{
				continue;
			}

			const auto edge = subtract(shadow->corners[1], shadow->corners[0]);
			const auto edge_length = std::sqrt(dot(edge, edge));
			const float normal[3]{shadow->normal[0] / size, shadow->normal[1] / size, shadow->normal[2] / size};
			const float tangent[3]{edge[0] / edge_length, edge[1] / edge_length, edge[2] / edge_length};
			world_surface surface{};
			surface.material = shadow->name;
			surface.source_material = &shadow->material;
			surface.casts_sun_shadow = true;
			for (const auto& corner : shadow->corners)
			{
				surface.vertices.emplace_back(make_vertex(corner.data(), uv, normal, tangent, 1.0f));
			}

			for (unsigned short i = 2; i < shadow->corners.size(); i++)
			{
				const auto previous = static_cast<unsigned short>(i - 1);
				surface.indices.insert(surface.indices.end(), {0, previous, i, 0, i, previous}); // from both sides
			}

			build.surfaces.emplace_back(std::move(surface));
		}
	}

	bool is_blocked(const map_source& source, const point& from, const point& direction)
	{
		find_shadows(source);
		return std::ranges::any_of(shadows, [&](const std::unique_ptr<pane_shadow>& shadow)
		{
			const auto& corners = shadow->corners;
			const auto along = dot(direction, shadow->normal);
			const auto distance = std::abs(along) > 1e-6f ? dot(subtract(corners[0], from), shadow->normal) / along : -1.0f;
			if (distance <= 0.0f)
			{
				return false;
			}

			const point hit{from[0] + direction[0] * distance, from[1] + direction[1] * distance, from[2] + direction[2] * distance};
			auto left = false, right = false;
			for (std::size_t i = 0; i < corners.size(); i++)
			{
				const auto side = dot(cross(subtract(corners[(i + 1) % corners.size()], corners[i]), subtract(hit, corners[i])), shadow->normal);
				left |= side > 0.0f;
				right |= side < 0.0f;
			}

			return left != right;
		});
	}
}
