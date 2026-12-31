#include <std_include.hpp>

#include "../include.hpp"
#include "gfximage.hpp"
#include "water.hpp"

#include <complex>
#include <numbers>

namespace zonetool::iw6::converter::iw7::water
{
	namespace
	{
		using complex_field = std::vector<std::complex<double>>;

		double get_sine(const int index)
		{
			return std::sin((index & 1023) * 2.0 * std::numbers::pi / 1024.0);
		}

		complex_field get_frequencies(const water_t* asset) // 0x14061F320
		{
			complex_field frequencies(static_cast<std::size_t>(asset->M) * asset->N);
			for (std::size_t i = 0; i < frequencies.size(); i++)
			{
				if (asset->wTerm[i] != 0.0f)
				{
					const auto index = static_cast<int>(asset->wTerm[i] * static_cast<float>(512.0 / std::numbers::pi)); // one second
					frequencies[i] = {get_sine(index + 255) * asset->H0X[i], get_sine(index) * asset->H0Y[i]};
				}
			}

			return frequencies;
		}

		void transform_line(complex_field& field, const std::size_t offset, const std::size_t stride, const std::size_t length)
		{
			complex_field line(length);
			for (std::size_t x = 0; x < length; x++)
			{
				for (std::size_t k = 0; k < length; k++)
				{
					const auto angle = 2.0 * std::numbers::pi * static_cast<double>(k * x % length) / static_cast<double>(length);
					line[x] += field[offset + k * stride] * std::polar(1.0, angle);
				}
			}

			for (std::size_t x = 0; x < length; x++)
			{
				field[offset + x * stride] = line[x];
			}
		}

		std::vector<std::uint8_t> get_heights(const water_t* asset)
		{
			const auto width = static_cast<std::size_t>(asset->M);
			const auto height = static_cast<std::size_t>(asset->N);
			auto field = get_frequencies(asset);
			for (std::size_t row = 0; row < height; row++)
			{
				transform_line(field, row * width, 1, width);
			}

			for (std::size_t column = 0; column < width; column++)
			{
				transform_line(field, column, width, height);
			}

			std::vector<std::uint8_t> heights(field.size());
			std::ranges::transform(field, heights.begin(), [&](const std::complex<double>& amplitude)
			{
				return static_cast<std::uint8_t>(std::min(std::abs(amplitude) / static_cast<double>(field.size()), 1.0) * 255.999);
			});

			return heights;
		}

		std::vector<std::uint8_t> get_half_size(const std::vector<std::uint8_t>& level, const std::size_t width, const std::size_t height)
		{
			const auto step_x = width > 1 ? 1 : 0;
			const auto step_y = height > 1 ? width : 0;
			std::vector<std::uint8_t> result;
			for (std::size_t y = 0; y < height; y += 2)
			{
				for (std::size_t x = 0; x < width; x += 2)
				{
					const auto* texel = &level[y * width + x];
					result.push_back(static_cast<std::uint8_t>((texel[0] + texel[step_x] + texel[step_y] + texel[step_x + step_y] + 2) / 4));
				}
			}

			return result;
		}
	}

	void dump(const water_t* asset)
	{
		if (!std::has_single_bit(static_cast<std::uint32_t>(asset->M)) || !std::has_single_bit(static_cast<std::uint32_t>(asset->N)))
		{
			throw std::runtime_error(std::format("water map \"{}\" has the size {}x{}", asset->image->name, asset->M, asset->N));
		}

		ZONETOOL_WARNING("Water \"%s\" does not move, IW7 has no wave simulation", asset->image->name);

		auto width = static_cast<std::size_t>(asset->M);
		auto height = static_cast<std::size_t>(asset->N);
		auto level = get_heights(asset);
		auto pixels = level;
		GfxImage image{};
		for (image.levelCount = 1; width > 1 || height > 1; image.levelCount++)
		{
			level = get_half_size(level, width, height);
			width = std::max<std::size_t>(width / 2, 1);
			height = std::max<std::size_t>(height / 2, 1);
			pixels.insert(pixels.end(), level.begin(), level.end());
		}

		image.name = asset->image->name;
		image.imageFormat = DXGI_FORMAT_R8_UNORM;
		image.mapType = MAPTYPE_2D;
		image.semantic = TS_FUNCTION;
		image.category = IMG_CATEGORY_LOAD_FROM_FILE;
		image.dataLen1 = static_cast<unsigned int>(pixels.size());
		image.dataLen2 = image.dataLen1;
		image.width = static_cast<unsigned short>(asset->M);
		image.height = static_cast<unsigned short>(asset->N);
		image.depth = 1;
		image.numElements = 1;
		image.pixelData = pixels.data();
		gfximage::dump(&image);
	}
}
