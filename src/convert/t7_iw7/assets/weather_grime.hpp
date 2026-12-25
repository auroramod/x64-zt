#pragma once

namespace zonetool::t7
{
	namespace converter::iw7::weather_grime
	{
		struct layer
		{
			const GfxImage* gloss_map = nullptr;
			const GfxImage* color_map = nullptr;
			const GfxImage* normal_map = nullptr;
			std::array<float, 3> direction{};
			std::array<float, 3> tint{};
			float tiling = 1.0f;
		};

		struct placed_surface
		{
			XModelMesh* mesh = nullptr;
			unsigned int index = 0;
			unsigned int lod = 0;
			std::vector<std::array<float, 4>> directions;
		};

		struct window
		{
			std::uint32_t width = 0;
			std::uint32_t height = 0;
			float origin[2] = { 0.0f, 0.0f };
			float span[2] = { 1.0f, 1.0f };
			bool repeats = true;
		};

		struct texel_frame
		{
			std::int16_t normal[3];
			std::int16_t tangent[3];
			std::int16_t handedness;
			std::uint16_t surface;
		};

		struct falloff
		{
			float threshold = 0.0f;
			float harshness = 0.0f;
		};

		void prepare(const GfxWorld* world);

		const layer* find(const Material* material);

		std::uint64_t fingerprint_of(const Material* material);

		std::vector<std::vector<float>> coverage_levels(const Material* material, const window& area, const falloff& edge,
			const std::vector<std::array<float, 3>>& normals, std::uint32_t levels);
	}
}
