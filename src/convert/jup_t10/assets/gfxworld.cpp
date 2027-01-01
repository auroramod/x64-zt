#include <std_include.hpp>

#include "../include.hpp"
#include "gfxworld.hpp"
#include "st_terrain.hpp"
#include "terrain_data.hpp"
#include "terrain_surfaces.hpp"
#include "gfximage.hpp"
#include "volumetriccloud.hpp"
#include "gradinglut.hpp"
#include "lightgrid.hpp"
#include "material.hpp"
#include "xsurface.hpp"
#include "xmodel.hpp"

#include <cmath>
#include <numeric>
#include <zlib.h>

#include <formats/archives/xpak.hpp>
#include <io/filesystem.hpp>
#include <jup/xpak.hpp>
#include <utils/io.hpp>

namespace zonetool::jup::converter::t10::gfxworld
{
	namespace
	{
		namespace target = zonetool::t10;

		struct packed_surface
		{
			unsigned int offset;
			unsigned int size;
		};

		struct packed_draw_verts
		{
			std::vector<target::XSurfaceTriCluster> clusters;
			std::string stream;
			std::unordered_map<unsigned int, packed_surface> surfaces;
		};

		using packed_zones = std::unordered_map<unsigned int, std::optional<packed_draw_verts>>;

		template <typename T>
		T* copy_array(const T* source, const std::size_t count, utils::memory::allocator& allocator)
		{
			if (!source || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<T>(count);
			std::memcpy(result, source, count * sizeof(T));
			return result;
		}

		template <typename T, typename S>
		T* copy_bytes(const S* source, const std::size_t size, utils::memory::allocator& allocator)
		{
			if (!source || !size)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<unsigned char>(size);
			std::memcpy(result, source, size);
			return reinterpret_cast<T*>(result);
		}

		unsigned short float_to_fp16(const float value)
		{
			std::uint32_t bits{};
			std::memcpy(&bits, &value, sizeof(bits));

			const auto sign = static_cast<unsigned short>((bits >> 16) & 0x8000u);
			const auto exp = static_cast<int>((bits >> 23) & 0xFFu) - 127 + 15;
			const auto mant = bits & 0x7FFFFFu;
			if (exp <= 0)
			{
				if (exp < -10)
				{
					return sign;
				}

				const auto shifted = (mant | 0x800000u) >> (13 - exp);
				return static_cast<unsigned short>(sign | ((shifted + 1u) >> 1));
			}

			if (exp >= 31)
			{
				return static_cast<unsigned short>(sign | 0x7C00u);
			}

			const auto rounded = (static_cast<unsigned int>(exp) << 10) + ((mant + 0x1000u) >> 13);
			return static_cast<unsigned short>(sign | std::min(rounded, 0x7C00u));
		}

		double fp16_to_double(const unsigned short value)
		{
			const auto exponent = (value >> 10) & 0x1F;
			const auto mantissa = value & 0x3FF;
			const auto magnitude = exponent ? std::ldexp(mantissa + 0x400, exponent - 25) : std::ldexp(mantissa, -24);
			return value & 0x8000 ? -magnitude : magnitude;
		}

		std::array<double, 3> get_volume_center(const vec4_t (&transform)[3])
		{
			const auto cofactor = [&](const unsigned int row, const unsigned int column)
			{
				const auto r0 = (row + 1) % 3, r1 = (row + 2) % 3;
				const auto c0 = (column + 1) % 3, c1 = (column + 2) % 3;
				return static_cast<double>(transform[r0][c0]) * transform[r1][c1] - static_cast<double>(transform[r0][c1]) * transform[r1][c0];
			};

			const auto determinant = transform[0][0] * cofactor(0, 0) + transform[0][1] * cofactor(0, 1) + transform[0][2] * cofactor(0, 2);
			std::array<double, 3> center{};
			for (auto axis = 0u; determinant != 0.0 && axis < 3; axis++)
			{
				for (auto row = 0u; row < 3; row++)
				{
					center[axis] += cofactor(row, axis) * (0.5 - transform[row][3]) / determinant;
				}
			}

			return center;
		}

		void convert_volume_transform(const vec4_t (&source)[3], target::GfxLightGridAtlasTransform& result)
		{
			const auto center = get_volume_center(source);
			for (auto row = 0u; row < 3; row++)
			{
				auto translation = static_cast<double>(source[row][3]);
				for (auto column = 0u; column < 3; column++)
				{
					auto& rotation = result.rotation[row * 3 + column];
					rotation = float_to_fp16(source[row][column]);
					translation += (source[row][column] - fp16_to_double(rotation)) * center[column]; // keeps the volume center exact
				}

				result.translation[row] = static_cast<float>(translation);
			}
		}

		float srgb_to_linear(const float value)
		{
			const auto c = std::clamp(value, 0.0f, 1.0f);
			return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
		}

		std::string read_rawfile_text(const RawFile* raw)
		{
			if (!raw || !raw->buffer || raw->len <= 0)
			{
				return {};
			}

			if (raw->compressedLen > 0)
			{
				std::string out(static_cast<std::size_t>(raw->len), '\0');
				auto size = static_cast<uLongf>(raw->len);
				if (uncompress(reinterpret_cast<Bytef*>(out.data()), &size,
					reinterpret_cast<const Bytef*>(raw->buffer), raw->compressedLen) != Z_OK)
				{
					return {};
				}

				out.resize(size);
				return out;
			}

			return std::string(raw->buffer, static_cast<std::size_t>(raw->len));
		}

		std::optional<std::string> parse_vision_string(const std::string& text, const std::string_view key)
		{
			const auto pos = text.find(key);
			if (pos == std::string::npos)
			{
				return {};
			}

			const auto q1 = text.find('"', pos + key.size());
			if (q1 == std::string::npos)
			{
				return {};
			}

			const auto q2 = text.find('"', q1 + 1);
			if (q2 == std::string::npos || q2 <= q1 + 1)
			{
				return {};
			}

			return text.substr(q1 + 1, q2 - q1 - 1);
		}

		std::optional<float> parse_vision_float(const std::string& text, const std::string_view key)
		{
			const auto raw = parse_vision_string(text, key);
			if (!raw)
			{
				return {};
			}

			try
			{
				return std::stof(*raw);
			}
			catch (...)
			{
				return {};
			}
		}

		std::optional<std::array<float, 3>> parse_vision_vec3(const std::string& text, const std::string_view key)
		{
			const auto raw = parse_vision_string(text, key);
			if (!raw)
			{
				return {};
			}

			std::array<float, 3> out{};
			std::istringstream stream(*raw);
			if (!(stream >> out[0] >> out[1] >> out[2]))
			{
				return {};
			}

			return out;
		}

		std::string find_map_vision_text(const GfxWorld* world)
		{
			const auto preferred = world->baseName && *world->baseName
				? xhash_from_name(std::format("vision/{}.vision", world->baseName)).value
				: 0ull;

			std::string fallback;
			std::string exact;
			db_enum_assets(ASSET_TYPE_RAWFILE, [&](void* header)
			{
				const auto* raw = static_cast<const RawFile*>(header);
				auto text = read_rawfile_text(raw);
				if (!parse_vision_float(text, "#x0a8205722fb04624a") || !parse_vision_float(text, "#x02301bd1bbf7bd9b0"))
				{
					return;
				}

				if (preferred && (raw->name.value & 0x7FFFFFFFFFFFFFFFull) == preferred)
				{
					exact = std::move(text);
				}
				else if (fallback.empty())
				{
					fallback = std::move(text);
				}
			});

			return exact.empty() ? fallback : exact;
		}

		void read_vision_float(const std::string& text, const std::string_view key, float& value)
		{
			value = parse_vision_float(text, key).value_or(value);
		}

		void read_vision_color(const std::string& text, const std::string_view key, vec3_t& value)
		{
			if (const auto color = parse_vision_vec3(text, key))
			{
				std::ranges::transform(*color, value, srgb_to_linear);
			}
		}

		void convert_atmospheric_fog(const std::string& vision, target::GfxPbgAtmosphericFog& fog)
		{
			read_vision_float(vision, "#x0fb2293284913da5", fog.ev);
			read_vision_float(vision, "#x0f20b8d6f1754f879", fog.startDistance);
			read_vision_float(vision, "#x0905f173a5ca3fef", fog.halfDistance);
			read_vision_float(vision, "#x02a65b4ca7c41ba30", fog.maxDistance);
			read_vision_float(vision, "#x0c7a0e6bd3ee8ef97", fog.skyDistance);
			read_vision_float(vision, "#x09cb2745a40b818db", fog.absorption);
			read_vision_float(vision, "#x02d725e6a9e05ce42", fog.baseHeight);
			read_vision_float(vision, "#x056e86cc101cec126", fog.halfHeight);
			fog.depthBelowBase = parse_vision_float(vision, "#x07b2c7881b36c84b9").value_or(0.0f);
			fog.constantDensity = parse_vision_float(vision, "#x0df72a5f7f292b5c7").value_or(0.0f);
			read_vision_color(vision, "#x056abb99d944feebb", fog.color);
			read_vision_color(vision, "#x0d4128630ca211ea9", fog.sunColor);
			read_vision_float(vision, "#x089a94552cff79a58", fog.sunAnisotropy);
			read_vision_float(vision, "#x090db71099e9df4a6", fog.sunBlend);
			read_vision_float(vision, "#x062c8f547e67a3753", fog.sunStartAngle);
			read_vision_float(vision, "#x0fea33e4ef0b55969", fog.sunEndAngle);
			fog.unknown2C = parse_vision_float(vision, "#x0e0ff0e14ef0b5b5d").value_or(1.0f);

			if (const auto direction = parse_vision_vec3(vision, "#x0909e0343c33f0296"))
			{
				constexpr auto rad_to_deg = 180.0f / 3.14159265358979323846f;
				const auto& d = *direction;
				fog.sunPitch = -std::asin(std::clamp(d[2], -1.0f, 1.0f)) * rad_to_deg;
				fog.sunYaw = std::atan2(d[1], d[0]) * rad_to_deg;
			}
		}

		const GfxFogSpline* find_fog_spline(const GfxWorld* world)
		{
			if (!world->baseName || !*world->baseName)
			{
				return nullptr;
			}

			const auto name = bare_hash(xhash_from_name(std::format("vision/{}.vision", world->baseName)).value);
			const GfxFogSpline* found = nullptr;
			db_enum_assets(ASSET_TYPE_FOG_SPLINE, [&](void* header)
			{
				const auto* spline = static_cast<const GfxFogSpline*>(header);
				if (bare_hash(spline->name.value) == name)
				{
					found = spline;
				}
			});

			return found;
		}

		std::vector<float> read_fog_curve(const GfxFogSpline* spline)
		{
			const auto* image = spline ? spline->image : nullptr;
			if (!image || image->format != GFX_PF_R16F || image->streamedPartCount || !image->pixels.residentData ||
				image->width < 2 || image->totalSize < image->width * sizeof(std::uint16_t))
			{
				return {};
			}

			std::vector<std::uint16_t> texels(image->width);
			std::memcpy(texels.data(), image->pixels.residentData, texels.size() * sizeof(std::uint16_t));

			std::vector<float> curve(texels.size());
			std::ranges::transform(texels, curve.begin(), half_float::half_to_float);
			return curve;
		}

		float fogged_distance(const std::vector<float>& curve, const float distance, const float max_distance)
		{
			const auto ratio = std::clamp(distance / max_distance, 0.0f, 1.0f);
			const auto u = (2.0f - ratio) * ratio * 0.9921875f + 0.00390625f;
			const auto last = static_cast<float>(curve.size() - 1);
			const auto texel = std::clamp(u * static_cast<float>(curve.size()) - 0.5f, 0.0f, last);
			const auto index = std::min(static_cast<std::size_t>(texel), curve.size() - 2);
			const auto value = std::lerp(curve[index], curve[index + 1], texel - static_cast<float>(index));
			return std::max(ratio - value, 0.0f) * max_distance;
		}

		void fit_fog_curve(const GfxFogSpline* spline, target::GfxPbgAtmosphericFog& fog) // T10 binds no curve (sub_68C7170)
		{
			const auto curve = read_fog_curve(spline);
			if (curve.empty() || spline->data.fogMaxDistance <= 0.0f || spline->data.fogHalfPlaneDistance <= 0.0f)
			{
				return;
			}

			const auto start = spline->data.fogStartDist;
			const auto max_distance = spline->data.fogMaxDistance;
			constexpr auto sample_count = 256;
			constexpr auto start_count = 256;

			std::array<float, sample_count> distances{};
			std::array<float, sample_count> fogged{};
			const auto first = std::max(start * 1.05f, max_distance * 0.001f);
			for (auto i = 0; i < sample_count; i++)
			{
				distances[i] = first * std::pow(max_distance / first, static_cast<float>(i) / (sample_count - 1));
				fogged[i] = fogged_distance(curve, distances[i] - start, max_distance);
			}

			auto best_error = std::numeric_limits<float>::max();
			auto best_start = start;
			auto best_slope = 1.0f;
			for (auto i = 0; i < start_count; i++)
			{
				const auto candidate = std::lerp(start, std::max(start, max_distance * 0.3f), static_cast<float>(i) / (start_count - 1));
				auto xt = 0.0f;
				auto xx = 0.0f;
				for (auto j = 0; j < sample_count; j++)
				{
					const auto x = std::max(distances[j] - candidate, 0.0f);
					xt += x * fogged[j] / distances[j];
					xx += x * x / distances[j];
				}

				const auto slope = xt / xx;
				auto error = 0.0f;
				for (auto j = 0; j < sample_count; j++)
				{
					const auto delta = slope * std::max(distances[j] - candidate, 0.0f) - fogged[j];
					error += delta * delta / distances[j];
				}

				if (error < best_error)
				{
					best_error = error;
					best_start = candidate;
					best_slope = slope;
				}
			}

			if (!(best_slope > 0.0f))
			{
				return;
			}

			fog.skyDistance = fogged_distance(curve, fog.skyDistance, max_distance) / best_slope;
			fog.startDistance = best_start;
			fog.halfDistance = spline->data.fogHalfPlaneDistance / best_slope;
			fog.maxDistance = fogged_distance(curve, max_distance, max_distance) / best_slope;
			ZONETOOL_INFO("fog curve %016llX: start %.0f, half %.0f, max %.0f, sky %.0f", bare_hash(spline->name.value),
				fog.startDistance, fog.halfDistance, fog.maxDistance, fog.skyDistance);
		}

		void convert_volumetric_fog(const std::string& vision, target::GfxPbgVolumetricFog& fog)
		{
			read_vision_float(vision, "#x04990438cf2a8553d", fog.density);
			fog.baseHeight = parse_vision_float(vision, "#x076b0f04ffbf82174").value_or(0.0f);
			fog.halfHeight = parse_vision_float(vision, "#x0ce13b28db3e95954").value_or(0.0f);
			if (fog.halfHeight <= 0.0f)
			{
				fog.halfHeight = 1000000.0f; // no height falloff
			}

			read_vision_color(vision, "#x09b31889c6fbe799c", fog.color);
			read_vision_float(vision, "#x0509dc618c2d756d5", fog.anisotropy);
			fog.scale = parse_vision_float(vision, "#x0235f7a0a2d539f42").value_or(1.0f);
			fog.sunScale = parse_vision_float(vision, "#x086bbbf9e810f61a6").value_or(1.0f);
			fog.lightScale = parse_vision_float(vision, "#x0f3b0d5749527c5b7").value_or(1.0f);
			fog.ambientScale = parse_vision_float(vision, "#x0a1d06c162f884cdc").value_or(1.0f);
			std::ranges::fill(fog.unknown30, 1.0f);
		}

		void dump_vision_set(const GfxWorld* world)
		{
			auto text = find_map_vision_text(world);
			if (text.empty() || !world->baseName || !*world->baseName)
			{
				return;
			}

			target::VisionSet vision{};
			vision.name = target::xhash_from_name(std::format("vision/{}.vision", world->baseName));
			vision.dataSize = static_cast<unsigned int>(text.size());
			vision.data = text.data();
			target::vision_set::dump(&vision);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_VISIONSET), target::get_asset_name(target::ASSET_TYPE_VISIONSET, &vision));
		}

		void dump_grading_clut(const GfxGradingClut* asset, utils::memory::allocator& allocator)
		{
			gfximage::dump(asset->hdrClutImage);

			target::GfxGradingClut converted{};
			converted.name.value = asset->name.value;
			converted.inputColorimetry = static_cast<target::GfxHdrGradingClutInputColorimetry>(asset->inputColorimetry);
			converted.outputColorimetry = static_cast<target::GfxHdrGradingClutOutputColorimetry>(asset->outputColorimetry);
			converted.clutSize = asset->clutSize;
			converted.hdrClutImage = name_reference<target::GfxImage>(asset->hdrClutImage->name.value, allocator);
			target::grading_clut::dump(&converted);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_GRADING_CLUT), target::get_asset_name(target::ASSET_TYPE_GRADING_CLUT, &converted));
		}

		target::GfxImage* dump_lut_strip(const std::string& name, std::vector<std::uint32_t> pixels, const target::GfxImage* template_lut, utils::memory::allocator& allocator)
		{
			target::GfxImage converted = *template_lut;
			converted.name = target::xhash(name);
			converted.width = 1024;
			converted.height = 32;
			converted.depth = 1;
			converted.numElements = 1;
			converted.totalSize = static_cast<unsigned int>(pixels.size() * sizeof(std::uint32_t));
			converted.streamedPartCount = 0;
			converted.streams = nullptr;
			converted.pixels.residentData = reinterpret_cast<char*>(pixels.data());

			target::gfx_image::dump(&converted);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_IMAGE),
				target::get_asset_name(target::ASSET_TYPE_IMAGE, &converted));
			return name_reference<target::GfxImage>(converted.name.value, allocator);
		}

		target::GfxImage* dump_converted_clut(const std::string& clut_name, const target::GfxImage* template_lut, utils::memory::allocator& allocator)
		{
			target::GfxImage* result = nullptr;
			if (clut_name.empty() || !template_lut)
			{
				return result;
			}

			const auto found = material::find_jup_grading_clut(clut_name, [&](const GfxGradingClut* clut)
			{
				dump_grading_clut(clut, allocator);
				if (clut->hdrClutImage->totalSize == 32u * 32u * 32u * 8u)
				{
					result = dump_lut_strip(clut_name + "_t10_clut", grading_lut::convert(clut->hdrClutImage->pixels.residentData), template_lut, allocator);
				}
			});

			if (!result)
			{
				ZONETOOL_WARNING("grading CLUT \"%s\" %s, the stock T10 LUT stays", clut_name.data(), found ? "is not 32x32x32 RGBA16" : "not found");
			}
			return result;
		}

		std::uint64_t dump_default_water_image()
		{
			static constexpr std::uint64_t k_default_water_image = 0x1b8cfbb9f67f2399ull;
			if (gfximage::is_dumped(k_default_water_image))
			{
				return k_default_water_image;
			}

			std::array<std::uint8_t, 0x40> pixels{};
			for (std::size_t i = 0; i < 4; i++)
			{
				pixels[i * 16 + 0] = 0x80;
				pixels[i * 16 + 1] = 0x80;
			}

			target::GfxImage image{};
			image.name.value = k_default_water_image;
			image.flags = static_cast<target::GfxImageFlags>(0x2003);
			image.totalSize = static_cast<unsigned int>(pixels.size());
			image.width = 1;
			image.height = 1;
			image.depth = 1;
			image.numElements = 4;
			image.format = static_cast<unsigned char>(target::GFX_PF_R8G8B8A8);
			image.unknown2B = 0x11;
			image.levelCount = 1;
			image.pixels.residentData = reinterpret_cast<char*>(pixels.data());

			target::gfx_image::dump(&image);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_IMAGE),
				target::get_asset_name(target::ASSET_TYPE_IMAGE, &image));
			return k_default_water_image;
		}

		target::GfxWorldWeatherVolumeLighting* clone_volume_lighting(const GfxWorld* world, utils::memory::allocator& allocator)
		{
			const auto* src = material::stock_pbg_baseline();
			const auto result = allocator.allocate<target::GfxWorldWeatherVolumeLighting>();
			if (!src)
			{
				ZONETOOL_WARNING("gfxworld \"%s\": stock T10 PBG baseline not loaded, volumeLighting is empty", xhash_name(world->name).data());
				return result;
			}

			*result = *src;
			result->pbgFlags = static_cast<unsigned short>(src->pbgFlags & ~target::PBG_FLAG_VISIBILITY); // glare from the vision set
			result->unknown458 = copy_array(src->unknown458, src->unknown450Count, allocator);
			result->unknown468 = copy_bytes<unsigned char>(src->unknown468, src->unknown460Count * 0x50, allocator);
			result->unknown478 = copy_bytes<unsigned char>(src->unknown478, src->unknown470Count * 0xD8, allocator);
			result->unknown488 = copy_bytes<unsigned char>(src->unknown488, src->unknown480Count * 0x54, allocator);
			result->unknown498 = copy_bytes<unsigned char>(src->unknown498, src->unknown490Count * 0xC, allocator);
			result->unknown4A0 = copy_array(src->unknown4A0, (src->unknown470Count + 0x1F) >> 5, allocator);
			result->exposures = copy_array(src->exposures, src->exposureCount, allocator);
			result->unknown4C0 = copy_bytes<unsigned char>(src->unknown4C0, src->unknown4B8Count * 0x20, allocator);
			result->unknown4D0 = copy_bytes<unsigned char>(src->unknown4D0, src->unknown4C8Count * 0x1525C, allocator);
			result->bloomCpuParams = copy_array(src->bloomCpuParams, src->bloomCount, allocator);
			result->bloomGpuParams = copy_array(src->bloomGpuParams, src->bloomCount, allocator);
			result->unknown508 = copy_bytes<unsigned char>(src->unknown508, src->unknown500Count * 0x290, allocator);
			result->unknown518 = copy_bytes<unsigned char>(src->unknown518, src->unknown500Count * 0xB4, allocator);
			result->atmosphericFogs = copy_array(src->atmosphericFogs, src->atmosphericFogCount, allocator);
			result->volumetricFogs = copy_array(src->volumetricFogs, src->volumetricFogCount, allocator);
			result->unknown558 = copy_bytes<unsigned char>(src->unknown558, src->unknown550Count * 0x78, allocator);
			result->unknown560 = src->unknown560 ? allocator.duplicate_string(src->unknown560) : nullptr;
			result->unknown568 = src->unknown568 ? allocator.duplicate_string(src->unknown568) : nullptr;
			result->unknown578 = copy_bytes<unsigned char>(src->unknown578, src->unknown570Count * 0x80, allocator);
			result->unknown580 = copy_array(src->unknown580, src->unknown570Count, allocator);
			result->unknown590 = copy_bytes<unsigned char>(src->unknown590, src->unknown588Count * 0x80, allocator);
			result->unknown598 = copy_array(src->unknown598, src->unknown588Count, allocator);
			result->unknown690 = copy_array(src->unknown690, src->unknown68ECount, allocator);
			result->unknown698 = copy_array(src->unknown698, src->unknown68ECount, allocator);

			const auto copy_lut = [&](target::GfxImage* img) -> target::GfxImage*
			{
				if (!img)
				{
					return nullptr;
				}

				material::register_donor_image(img);
				return name_reference<target::GfxImage>(img->name.value, allocator);
			};

			const auto text = find_map_vision_text(world);
			const auto clut_name = parse_vision_string(text, "#x0296239ab95968496").value_or("");
			result->bloomCurveImage = copy_lut(src->bloomCurveImage);

			if (const auto converted_lut = !text.empty() ? dump_converted_clut(clut_name, src->gradingLut, allocator) : nullptr)
			{
				result->gradingLut = converted_lut;
				result->displayLut = dump_lut_strip(clut_name + "_t10_identity", grading_lut::identity(), src->gradingLut, allocator);
				ZONETOOL_INFO("gfxworld \"%s\": converted grading CLUT \"%s\" -> hash_%016llx",
					xhash_name(world->name).data(), clut_name.data(), converted_lut->name.value);
			}
			else
			{
				result->gradingLut = copy_lut(src->gradingLut);
				result->displayLut = copy_lut(src->displayLut);
			}

			if (text.empty())
			{
				ZONETOOL_WARNING("gfxworld \"%s\": no map vision text, the exposure, bloom and fog are stock values", xhash_name(world->name).data());
				return result;
			}

			result->pbgFlags &= ~(target::PBG_FLAG_EXPOSURE | target::PBG_FLAG_BLOOM); // from the vision set, as in JUP
			const auto* fog_spline = find_fog_spline(world);
			for (auto i = 0u; i < result->atmosphericFogCount; i++)
			{
				convert_atmospheric_fog(text, result->atmosphericFogs[i]);
				fit_fog_curve(fog_spline, result->atmosphericFogs[i]);
			}

			for (auto i = 0u; i < result->volumetricFogCount; i++)
			{
				convert_volumetric_fog(text, result->volumetricFogs[i]);
			}

			return result;
		}

		void convert_sky_illumination(const GfxWorldImages17D0& source, target::GfxWorldImages& result, utils::memory::allocator& allocator)
		{
			if (!source.unknown0 || !source.unknown8 || !source.unknown10 || !source.unknown18 || source.boundsMax[0] <= source.boundsMin[0])
			{
				return;
			}

			result.unknown0[0] = name_reference<target::GfxImage>(source.unknown0->name.value, allocator);
			result.unknown0[1] = name_reference<target::GfxImage>(source.unknown8->name.value, allocator);
			result.unknown0[2] = name_reference<target::GfxImage>(source.unknown10->name.value, allocator);
			result.unknown0[3] = name_reference<target::GfxImage>(source.unknown18->name.value, allocator);
			std::memcpy(result.boundsMin, source.boundsMin, sizeof(result.boundsMin));
			std::memcpy(result.boundsMax, source.boundsMax, sizeof(result.boundsMax));
			std::memcpy(result.gridBounds, source.gridBounds, sizeof(result.gridBounds));
			std::memcpy(result.uvScaleBias, source.uvScaleBias, sizeof(result.uvScaleBias));
			std::memcpy(result.skyBasis, source.skyBasis, sizeof(result.skyBasis));

			const vec4_t inv_basis[3] = {
				{0.25f, 0.5f, 0.25f, 0.0f},
				{0.5f, 0.0f, -0.5f, 0.0f},
				{-0.25f, 0.5f, -0.25f, 0.0f},
			};
			std::memcpy(result.skyInvBasis, inv_basis, sizeof(result.skyInvBasis));
			std::memcpy(result.gridDims, source.gridDims, sizeof(result.gridDims));

			result.blobCount = 1;
			result.blobs = allocator.allocate_array<target::GfxWorldImageBlob>(1);
			std::memcpy(result.blobs[0].skyScale, source.skyScale, sizeof(result.blobs[0].skyScale));
			std::memcpy(result.blobs[0].skyBias, source.skyBias, sizeof(result.blobs[0].skyBias));
			std::memcpy(result.blobs[0].skySH, source.skySH, sizeof(result.blobs[0].skySH));
			std::memcpy(result.blobs[0].skySH2, source.skySH, sizeof(result.blobs[0].skySH2));
		}

		std::vector<const GfxWorldTransientZone*> find_transient_zones(const GfxWorld* world)
		{
			std::vector<const GfxWorldTransientZone*> result;
			for (auto i = 0u; i < world->transientZoneCount && i < std::size(world->transientZones); i++)
			{
				if (!world->transientZones[i])
				{
					continue;
				}

				if (const auto* zone = static_cast<const GfxWorldTransientZone*>(db_find_asset(
					ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE, xhash_name(world->transientZones[i]->name))))
				{
					result.push_back(zone);
				}
			}
			return result;
		}

		std::optional<target::GfxWorldFallbackProbe> find_volume_fallback_probe(const GfxWorld* world)
		{
			for (const auto* zone : find_transient_zones(world))
			{
				if (const auto probe = lightgrid::volume_fallback_probe(zone->lightGrid.volume))
				{
					return probe;
				}
			}
			return {};
		}

		std::vector<lightgrid::chunk_bounds> find_light_grid_bounds(const GfxWorld* world)
		{
			std::vector<lightgrid::chunk_bounds> result;
			for (const auto* zone : find_transient_zones(world))
			{
				const auto* chunks = zone->lightGrid.chunks;
				if (!chunks || !chunks->chunkCount || !chunks->chunks)
				{
					if (const auto bounds = lightgrid::volume_bounds(zone->lightGrid.volume))
					{
						result.push_back(*bounds);
					}
					continue;
				}

				for (auto i = 0u; i < chunks->chunkCount; i++)
				{
					if (!chunks->chunks[i])
					{
						continue;
					}

					const auto& chunk = *chunks->chunks[i];
					auto& bounds = result.emplace_back();
					std::memcpy(bounds.min, chunk.min, sizeof(bounds.min));
					std::memcpy(bounds.max, chunk.max, sizeof(bounds.max));
					std::memcpy(bounds.dim, chunk.dim, sizeof(bounds.dim));
					bounds.cell_size = chunk.dim[0] ? (chunk.max[0] - chunk.min[0]) / static_cast<float>(chunk.dim[0]) : 2048.0f;
				}
			}
			return result;
		}

		std::optional<lightgrid::chunk_bounds> merge_light_grid_bounds(const std::vector<lightgrid::chunk_bounds>& zones)
		{
			if (zones.empty())
			{
				return {};
			}

			auto result = zones.front();
			if (zones.size() == 1)
			{
				return result;
			}

			for (const auto& zone : zones)
			{
				if (zone.cell_size != result.cell_size)
				{
					ZONETOOL_WARNING("gfxworld: light grid cell sizes %g and %g differ", zone.cell_size, result.cell_size);
				}

				for (auto axis = 0u; axis < 3; axis++)
				{
					result.min[axis] = std::min(result.min[axis], zone.min[axis]);
					result.max[axis] = std::max(result.max[axis], zone.max[axis]);
				}
			}

			for (auto axis = 0u; axis < 3; axis++)
			{
				result.dim[axis] = static_cast<unsigned int>(std::lround((result.max[axis] - result.min[axis]) / result.cell_size));
			}
			return result;
		}

		bool is_fallback_probe(const target::GfxWorldFallbackProbe& probe)
		{
			return probe.unknown36[0] == 0x3C00 && probe.unknown36[1] == 0x3C00 && !probe.unknown3A[0];
		}

		void convert_fallback_probes(const GfxWorld* world, target::GfxWorldData& data, utils::memory::allocator& allocator)
		{
			auto count = static_cast<int>(world->outdoorLookupMatrixCount);
			auto* probes = copy_bytes<target::GfxWorldFallbackProbe>(world->outdoorLookupMatrices, count * sizeof(target::GfxWorldFallbackProbe), allocator);
			if (!count || !probes || !is_fallback_probe(probes[0]))
			{
				const auto probe = find_volume_fallback_probe(world);
				if (!probe)
				{
					ZONETOOL_WARNING("gfxworld \"%s\": no fallback probe, distant fog has no sky light", world->baseName);
				}

				count = probe ? 1 : 0;
				probes = probe ? allocator.allocate<target::GfxWorldFallbackProbe>() : nullptr;
				if (probe)
				{
					*probes = *probe;
				}
			}

			data.fallbackProbeCount = count;
			data.fallbackProbes = probes;
			data.fallbackProbeCount2 = count;
			data.fallbackProbes2 = copy_bytes<target::GfxWorldFallbackProbe>(probes, count * sizeof(target::GfxWorldFallbackProbe), allocator);
		}

		void convert_light_grid_zones(const GfxWorld* world, target::GfxWorldData& data, utils::memory::allocator& allocator)
		{
			const auto bounds = merge_light_grid_bounds(find_light_grid_bounds(world));
			if (!bounds)
			{
				return;
			}

			const auto multiple_chunks = world->unknown1618[0] == target::GFX_LIGHT_GRID_TYPE_GPU_CHUNKS;
			data.lightGridType = multiple_chunks ? target::GFX_LIGHT_GRID_TYPE_GPU_CHUNKS : target::GFX_LIGHT_GRID_TYPE_GPU;
			data.neuralLightGridAvailable = 1;
			data.lightingZoneCount = 1;
			data.lightingZoneBounds = allocator.allocate<target::Bounds>();
			for (auto axis = 0u; axis < 3; axis++)
			{
				data.lightingZoneBounds->midPoint[axis] = (bounds->min[axis] + bounds->max[axis]) * 0.5f;
				data.lightingZoneBounds->halfSize[axis] = (bounds->max[axis] - bounds->min[axis]) * 0.5f;
				data.lightGridZones[0].min[axis] = bounds->min[axis];
				data.lightGridZones[0].max[axis] = bounds->max[axis];
				data.lightGridZones[0].dim[axis] = bounds->dim[axis];
			}

			data.lightGridZones[0].cellSize = bounds->cell_size;
		}

		const GfxWorldSurface* world_surfaces(const GfxWorld* world)
		{
			return reinterpret_cast<const GfxWorldSurface*>(world->surfaces.surfaces);
		}

		const unsigned short* world_surface_zones(const GfxWorld* world)
		{
			return reinterpret_cast<const unsigned short*>(world->surfaces.surfaceTransientZones);
		}

		const GfxWorld* find_world()
		{
			const GfxWorld* world{};
			db_enum_assets(ASSET_TYPE_GFXWORLD, [&](void* header)
			{
				world = static_cast<const GfxWorld*>(header);
			});
			return world;
		}

		std::optional<unsigned int> find_zone_index(const GfxWorld* world, const GfxWorldTransientZone* zone)
		{
			for (auto i = 0u; i < world->transientZoneCount && i < std::size(world->transientZones); i++)
			{
				if (world->transientZones[i] && world->transientZones[i]->name.value == zone->name.value)
				{
					return i;
				}
			}
			return {};
		}

		std::optional<packed_draw_verts> pack_draw_verts(const GfxWorld* world, const unsigned int zone_index, const GfxWorldTransientZone* zone)
		{
			const auto& verts = zone->drawVerts;
			if (!verts.unknown20Count)
			{
				return packed_draw_verts{};
			}

			const auto infos = world_surfaces(world);
			const auto zones = world_surface_zones(world);
			const auto clusters = reinterpret_cast<const XSurfaceTriCluster*>(verts.unknown20);
			if (!infos || !zones || !clusters || !verts.unknown28)
			{
				return {};
			}

			const auto name = xhash_name(zone->name);
			const std::string packed(verts.unknown28, verts.unknown28Size);
			packed_draw_verts result;
			result.clusters.resize(verts.unknown20Count);
			for (auto surface = 0u; surface < world->surfaces.count; surface++)
			{
				const auto& info = infos[surface];
				if (zones[surface] != zone_index || !info.clusterCount)
				{
					continue;
				}

				const auto base = static_cast<unsigned int>(result.stream.size());
				for (auto c = info.firstCluster; c < info.firstCluster + info.clusterCount; c++)
				{
					if (c >= verts.unknown20Count)
					{
						ZONETOOL_ERROR("gfxworldtransientzone \"%s\": surface %u has cluster %u of %u", name.data(), surface, c, verts.unknown20Count);
						return {};
					}

					const auto& cluster = clusters[c];
					const auto triangles = xsurface::unpack_cluster(packed, static_cast<std::size_t>(info.packedIndexOffset) + cluster.packedIndexOffset,
						cluster.vertCount, cluster.triCount);
					if (!triangles || !cluster.vertCount || !cluster.triCount)
					{
						ZONETOOL_ERROR("gfxworldtransientzone \"%s\": cluster %u has bad packed indices", name.data(), c);
						return {};
					}

					auto& converted = result.clusters[c];
					converted.mins = cluster.mins;
					converted.maxs = cluster.maxs;
					converted.triOffset = cluster.triOffset;
					converted.lastTri = cluster.triCount - 1u;
					converted.vertListOffset = cluster.vertListOffset;
					converted.lastVert = cluster.vertCount - 1u;
					converted.packedIndexOffset = static_cast<unsigned int>(result.stream.size()) - base;
					result.stream += xsurface::pack_cluster(*triangles, cluster.vertCount, converted.indexDeltaBits);
				}

				result.surfaces[surface] = {base, static_cast<unsigned int>(result.stream.size()) - base};
			}

			return result;
		}

		packed_zones pack_world_zones(const GfxWorld* world)
		{
			packed_zones result;
			const auto zones = world_surface_zones(world);
			for (auto i = 0u; zones && i < world->surfaces.count; i++)
			{
				const auto zone_index = zones[i];
				if (result.contains(zone_index) || zone_index >= std::size(world->transientZones) || !world->transientZones[zone_index])
				{
					continue;
				}

				const auto zone = static_cast<const GfxWorldTransientZone*>(db_find_asset(ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE,
					xhash_name(world->transientZones[zone_index]->name)));
				result.emplace(zone_index, zone ? pack_draw_verts(world, zone_index, zone) : std::nullopt);
			}
			return result;
		}

		const packed_surface* find_packed_surface(const GfxWorld* world, const packed_zones& packed, const unsigned int surface)
		{
			const auto entry = packed.find(world_surface_zones(world)[surface]);
			if (entry == packed.end() || !entry->second)
			{
				return nullptr;
			}

			const auto found = entry->second->surfaces.find(surface);
			return found != entry->second->surfaces.end() ? &found->second : nullptr;
		}

		unsigned short convert_surface_mask(const unsigned short mask)
		{
			if (mask == GFX_SURFACE_MASK_TESSELLATED)
			{
				return convert_surface_mask(GFX_SURFACE_MASK_OPAQUE); // T10 donors have no tessellation
			}

			auto result = static_cast<unsigned short>(mask | 0x80);
			if (mask & 0x8)
			{
				result |= 0x100;
			}
			return result;
		}

		unsigned char* convert_surface_records(const GfxWorld* world, const packed_zones& packed, utils::memory::allocator& allocator)
		{
			const auto infos = world_surfaces(world);
			const auto count = world->surfaces.count;
			if (!infos || !world->surfaces.surfaceTransientZones || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::GfxWorldSurface>(count);
			for (auto i = 0u; i < count; i++)
			{
				const auto& info = infos[i];
				auto& converted = result[i];
				converted.xyzOffset = info.xyzOffset;
				converted.vertListOffset = info.vertListOffset;
				converted.firstCluster = info.firstCluster;
				converted.ugbIndex = info.ugbIndex;
				converted.materialIndex = info.materialIndex;
				converted.triCount = info.triCount;
				converted.clusterCount = info.clusterCount;
				converted.vertexCount = info.vertexCount;
				converted.transientZone = info.transientZone;
				converted.unknown1C = convert_surface_mask(info.unknown1C);
				converted.flags = static_cast<unsigned short>(info.flags & ~0x40);
				converted.unknown20 = info.unknown20;
				converted.unknown22 = info.unknown22;
				converted.packedIndexOffset = info.packedIndexOffset;

				if (const auto packed_info = find_packed_surface(world, packed, i))
				{
					converted.packedIndexOffset = packed_info->offset;
				}
				else if (info.clusterCount && world->transientZones[info.transientZone])
				{
					ZONETOOL_WARNING("gfxworld: surface %u has no repacked indices", i);
				}
			}

			return reinterpret_cast<unsigned char*>(result);
		}

		unsigned char* convert_ugb_surf_data(const GfxWorld* world, const packed_zones& packed, utils::memory::allocator& allocator)
		{
			const auto count = world->surfaces.ugbSurfDataCount;
			const auto source = reinterpret_cast<const GfxWorldUgbSurfData*>(world->surfaces.ugbSurfData);
			if (!source || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::GfxWorldUgbSurfData>(count);
			static_assert(sizeof(target::GfxWorldUgbSurfData) == sizeof(GfxWorldUgbSurfData));
			std::memcpy(result, source, count * sizeof(target::GfxWorldUgbSurfData));

			const auto infos = world_surfaces(world);
			for (auto i = 0u; infos && i < world->surfaces.count; i++)
			{
				const auto packed_info = find_packed_surface(world, packed, i);
				if (!packed_info || infos[i].ugbIndex >= count)
				{
					continue;
				}

				auto& ugb = result[infos[i].ugbIndex];
				ugb.packedIndexOffset = packed_info->offset;
				ugb.packedIndexSize = packed_info->size;
				if (infos[i].flags & GFX_WORLD_SURFACE_WIND)
				{
					ugb.colorOffset = 0; // wind weights, opacity in T10
				}
			}

			return reinterpret_cast<unsigned char*>(result);
		}

		unsigned char* convert_surface_groups(const GfxWorld* world, unsigned int& count, utils::memory::allocator& allocator)
		{
			const auto& surfaces = world->surfaces;
			if (!surfaces.surfaceGroups || !surfaces.surfaceGroupCount)
			{
				return nullptr;
			}

			const auto map_ents = static_cast<const MapEnts*>(db_find_asset(ASSET_TYPE_MAP_ENTS, xhash_name(world->name)));
			count = std::max(surfaces.surfaceGroupCount, map_ents ? map_ents->numSubModels : 0);

			const auto result = allocator.allocate_array<target::GfxWorldSurfaceGroup>(count);
			for (auto i = 0u; i < surfaces.surfaceGroupCount; i++)
			{
				const auto& group = surfaces.surfaceGroups[i];
				auto& converted = result[i];
				std::memcpy(converted.unknown0, group.unknown0, sizeof(converted.unknown0));
				std::memcpy(&converted.bounds, &group.bounds, sizeof(converted.bounds));
				converted.startSurfIndex = group.startSurfIndex;
				converted.endSurfIndex = group.endSurfIndex;
			}

			for (auto i = surfaces.surfaceGroupCount; i < count; i++)
			{
				const auto& bounds = map_ents->cmodels[i].bounds;
				auto& converted = result[i];
				for (auto axis = 0u; axis < 3; axis++)
				{
					converted.bounds.midPoint[axis] = bounds.midPoint[axis];
					converted.bounds.halfSize[axis] = bounds.halfSize[axis] - 1.0f;
				}

				converted.startSurfIndex = surfaces.count;
				converted.endSurfIndex = surfaces.count;
			}

			return reinterpret_cast<unsigned char*>(result);
		}

		void convert_surfaces(const GfxWorld* world, target::GfxWorldSurfaces& result, utils::memory::allocator& allocator)
		{
			const auto& surfaces = world->surfaces;
			const auto packed = pack_world_zones(world);
			const auto count = surfaces.count;

			result.count = count;
			std::memcpy(result.unknown4, &surfaces.worldSurfaceCount, sizeof(result.unknown4));
			result.ugbSurfDataCount = surfaces.ugbSurfDataCount;
			result.materialCount = surfaces.materialCount;
			result.unknownB0Size = (surfaces.materialCount + 3) & ~3u;
			std::memcpy(result.unknown18, surfaces.unknown14, sizeof(result.unknown18));

			result.surfaceGroups = convert_surface_groups(world, result.surfaceGroupCount, allocator);
			result.surfaceIndices = copy_bytes<unsigned int>(surfaces.surfaceIndices, count * sizeof(unsigned int), allocator);
			result.surfaces = convert_surface_records(world, packed, allocator);
			result.surfaceBounds = copy_bytes<unsigned char>(surfaces.surfaceBounds, count * sizeof(Bounds), allocator);
			result.surfaceTransientZones = copy_bytes<unsigned short>(surfaces.surfaceTransientZones, count * sizeof(unsigned short), allocator);

			if (surfaces.materials && surfaces.materialCount)
			{
				result.materials = allocator.allocate_array<target::Material*>(surfaces.materialCount);
				for (auto i = 0u; i < surfaces.materialCount; i++)
				{
					result.materials[i] = surfaces.materials[i] ? name_reference<target::Material>(surfaces.materials[i]->name.value, allocator) : nullptr;
				}
			}

			result.unknownB0 = allocator.allocate_array<unsigned char>(result.unknownB0Size);
			result.ugbSurfData = convert_ugb_surf_data(world, packed, allocator);
			result.vertexQuantization = copy_bytes<unsigned char>(surfaces.vertexQuantization, surfaces.ugbSurfDataCount * 0x10, allocator);
			std::memcpy(result.unknownD0, surfaces.unknownB8, sizeof(result.unknownD0));

			std::memcpy(result.unknownF0.unknown0, surfaces.unknownD8.unknown0, sizeof(result.unknownF0.unknown0));
			result.unknownF0.unknown8Count = surfaces.unknownD8.unknown8;
			result.unknownF0.unknownCCount = surfaces.unknownD8.unknownC;
			std::memcpy(result.unknownF0.unknown10, surfaces.unknownD8.unknown10, sizeof(result.unknownF0.unknown10));
			result.unknownF0.unknown20 = copy_bytes<unsigned int>(surfaces.unknownD8.unknown20, surfaces.unknownD8.unknown8 * sizeof(unsigned int), allocator);
			result.unknownF0.unknown28 = copy_bytes<unsigned int>(surfaces.unknownD8.unknown28, surfaces.unknownD8.unknownC * sizeof(unsigned int), allocator);

			result.unknown124Count = surfaces.unknown10C;
			result.unknown128 = copy_bytes<unsigned char>(surfaces.unknown110, surfaces.unknown10C * 0x20, allocator);
			result.unknown120Count = surfaces.unknown108;
			result.unknown130 = copy_bytes<unsigned char>(surfaces.unknown118, surfaces.unknown108 * 0x30, allocator);
			result.unknown138 = copy_bytes<unsigned int>(surfaces.unknown120, ((surfaces.unknown108 + 0x1F) >> 5) * sizeof(unsigned int), allocator);
			result.unknown140Count = surfaces.unknown128;
			result.unknown148 = copy_bytes<unsigned char>(surfaces.unknown130, surfaces.unknown128 * 0x28, allocator);
			result.unknown160 = copy_bytes<unsigned int>(surfaces.unknown148, surfaces.unknown128 * sizeof(unsigned int), allocator);
			result.unknown154Count = surfaces.unknown13C;
			result.unknown158 = copy_bytes<unsigned char>(surfaces.unknown140, surfaces.unknown13C * 0x10, allocator);
			if (surfaces.materialFlags && surfaces.materialCount)
			{
				result.materialFlags = allocator.allocate_array<unsigned int>(surfaces.materialCount);
				std::fill_n(result.materialFlags, surfaces.materialCount, 0xFFFFFFFFu); // no tessellation constants
			}
		}

		void convert_primary_light_counts(const GfxWorldCells& cells, target::GfxWorldPrimaryLightCounts& result)
		{
			result.lastSunPrimaryLightIndex = cells.lastSunPrimaryLightIndex;
			result.primaryLightCount = cells.primaryLightCount;
			result.firstMutablePrimaryLight = cells.firstMutablePrimaryLight;
			result.mutablePrimaryLightCount = cells.mutablePrimaryLightCount;
			result.firstStaticScriptablesPrimaryLight = cells.firstStaticScriptablesPrimaryLight;
			result.staticScriptablesPrimaryLightCount = cells.staticScriptablesPrimaryLightCount;
			result.firstStaticScriptablePrimaryLight = cells.firstStaticScriptablePrimaryLight;
			result.staticScriptablePrimaryLightCount = cells.staticScriptablePrimaryLightCount;
			result.firstMovingScriptablePrimaryLight = cells.firstMovingScriptablePrimaryLight;
			result.movingScriptablePrimaryLightCount = cells.movingScriptablePrimaryLightCount;
			result.staticSpotOmniPrimaryLightCountAligned = cells.staticSpotOmniPrimaryLightCountAligned;
			result.shadowBitsArrayPitch = cells.shadowBitsArrayPitch;
		}

		unsigned int word_count(const unsigned int bit_count)
		{
			return (bit_count + 31) / 32;
		}

		const terrain_surfaces::world_terrain* append_terrain(const GfxWorld* world, target::GfxWorldData& result, utils::memory::allocator& allocator)
		{
			const auto* terrain = terrain_surfaces::find();
			if (!terrain)
			{
				return nullptr;
			}

			const auto zone = static_cast<const GfxWorldTransientZone*>(db_find_asset(ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE,
				xhash_name(world->transientZones[terrain->zone]->name)));
			const auto packed = pack_draw_verts(world, terrain->zone, zone);
			if (!packed)
			{
				return nullptr;
			}

			terrain_surfaces::append_to_world(*terrain, {
				.zone = terrain->zone,
				.vertices = zone->drawVerts.posDataSize,
				.indices = zone->drawVerts.indexCount,
				.clusters = static_cast<unsigned int>(packed->clusters.size()),
				.packed_indices = static_cast<unsigned int>(packed->stream.size()),
			}, result, allocator);
			return terrain;
		}

		void convert_dpvs_counts(const GfxWorldDpvsStatic& dpvs, target::GfxWorldData& result)
		{
			result.smodelCollectionWordCount = word_count(result.smodels.collectionCount);
			result.surfaceWordCount = word_count(result.surfaces.count);
			result.unknown6240WordCount = word_count(result.surfaces.unknown140Count);
			result.unknown6244WordCount = word_count(result.surfaces.unknown154Count);
			result.unknown6248 = dpvs.smodelCollectionCount;
			result.unknown624C = dpvs.unknown14;
			result.unknown6250 = dpvs.unknown18;
			result.primaryLightWordCount = dpvs.primaryLightWordCount;
			result.probeInstanceWordCount = word_count(result.reflectionProbes.probeCount);
			result.spotOmniLightBitCount = dpvs.spotOmniLightBitCount;
			result.clientWordCount = 7040; // TODO: stock T10 value (3 of 3 maps), JUP has 5504
			result.lightClientWordCount = result.clientWordCount * result.primaryLightWordCount;
			result.umbraType3WordCount = dpvs.umbraType3WordCount;
			result.decalVolumeWordCount = word_count(result.decalVolumes.unknown8Count);
			result.dynEntWordCount = dpvs.dynEntWordCount;
			result.dynEntCount = dpvs.dynEntCount;
			result.dynEntBitCount = dpvs.dynEntBitCount;
			result.dynEntLightBitCount = dpvs.dynEntLightBitCount;
		}

		void convert_dpvs_planes(const GfxWorldDpvsPlanes& planes, target::GfxWorldDpvsPlanes& result, utils::memory::allocator& allocator)
		{
			const auto nodes = reinterpret_cast<const GfxWorldAabbNode*>(planes.nodes);
			if (!nodes || !planes.nodeCount)
			{
				return;
			}

			const auto converted_nodes = allocator.allocate_array<target::GfxWorldAabbNode>(planes.nodeCount);
			for (auto i = 0u; i < planes.nodeCount; i++)
			{
				const auto& node = nodes[i];
				auto& converted = converted_nodes[i];
				std::memcpy(&converted.bounds, &node.bounds, sizeof(converted.bounds));
				converted.startSurfIndex = node.startSurfIndex;
				converted.endSurfIndex = node.endSurfIndex;
				converted.surfaceCount = 0;
				converted.childCount = node.childCount;
				converted.startSmodelIndex = node.startSmodelIndex;
				converted.endSmodelIndex = node.endSmodelIndex;
				converted.smodelCount = 0;
				converted.childrenOffset = node.childrenOffset / static_cast<int>(sizeof(GfxWorldAabbNode))
					* static_cast<int>(sizeof(target::GfxWorldAabbNode));
			}

			result.nodeCount = planes.nodeCount;
			result.nodes = reinterpret_cast<unsigned char*>(converted_nodes);
			result.surfaceIndexCount = planes.surfaceIndexCount;
			result.surfaceIndices = copy_array(planes.surfaceIndices, planes.surfaceIndexCount, allocator);
			result.smodelIndexCount = planes.smodelIndexCount;
			result.smodelIndices = copy_array(planes.smodelIndices, planes.smodelIndexCount, allocator);
		}

		target::GfxWorldHeightfield* convert_heightfields(const GfxWorldUnknown1A70* source, const unsigned int count, utils::memory::allocator& allocator)
		{
			if (!source || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::GfxWorldHeightfield>(count);
			for (auto i = 0u; i < count; i++)
			{
				static_assert(sizeof(result[i].unknown0) == offsetof(GfxWorldUnknown1A70, unknown58));
				std::memcpy(result[i].unknown0, &source[i], sizeof(result[i].unknown0));
				result[i].image = source[i].unknown58 ? name_reference<target::GfxImage>(source[i].unknown58->name.value, allocator) : nullptr;
			}
			return result;
		}

		template <typename Target, typename Source>
		Target** asset_references(Source* const* assets, const unsigned int count, utils::memory::allocator& allocator)
		{
			if (!assets || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<Target*>(count);
			for (auto i = 0u; i < count; i++)
			{
				result[i] = assets[i] ? name_reference<Target>(assets[i]->name.value, allocator) : nullptr;
			}
			return result;
		}

		target::GfxImage** image_references(GfxImage* const* images, const unsigned int count, utils::memory::allocator& allocator)
		{
			return asset_references<target::GfxImage>(images, count, allocator);
		}

		unsigned int convert_probe_image_indirection(const unsigned int value)
		{
			return ((value >> 20) << 16) | (value & 0xFFFFF);
		}

		void convert_probe_volumes(const GfxWorldReflectionProbes& source, target::GfxWorldReflectionProbes& result, utils::memory::allocator& allocator)
		{
			if (source.unknown70 && source.unknown68)
			{
				result.volumeCount = source.unknown68;
				result.volumes = allocator.allocate_array<target::GfxWorldProbeVolume>(source.unknown68);
				for (auto i = 0u; i < source.unknown68; i++)
				{
					const auto& volume = source.unknown70[i];
					result.volumes[i].count = volume.unknown0;
					result.volumes[i].probes = copy_bytes<target::GfxWorldProbeVolumeProbe>(volume.unknown8,
						volume.unknown0 * sizeof(target::GfxWorldProbeVolumeProbe), allocator);
				}
				return;
			}

			if (!source.unknown60 || !source.unknown58)
			{
				return;
			}

			result.volumeCount = source.unknown58;
			result.volumes = allocator.allocate_array<target::GfxWorldProbeVolume>(source.unknown58);
			for (auto i = 0u; i < source.unknown58; i++)
			{
				result.volumes[i].count = 1;
				result.volumes[i].probes = allocator.allocate<target::GfxWorldProbeVolumeProbe>();
				result.volumes[i].probes->probeIndex = static_cast<unsigned short>(i);
			}
		}

		target::GfxTransientReflectionProbes* convert_transient_reflection_probes(const GfxWorldReflectionProbes& source, utils::memory::allocator& allocator)
		{
			if (!source.unknown60 || !source.unknown58)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::GfxTransientReflectionProbes>();
			result->probeCount = static_cast<unsigned short>(source.unknown58);
			result->instances = allocator.allocate_array<unsigned short>(source.unknown58);
			result->probes = allocator.allocate_array<target::GfxTransientReflectionProbe>(source.unknown58);
			for (auto i = 0u; i < source.unknown58; i++)
			{
				result->instances[i] = static_cast<unsigned short>(i);
				std::memcpy(result->probes[i].unknown0, source.unknown60 + i * sizeof(result->probes[i].unknown0), sizeof(result->probes[i].unknown0));
				result->probes[i].unknownF8 = 300.0f; // TODO: stock T10 value (144 of 144 probes)
			}
			return result;
		}

		void convert_reflection_probes(const GfxWorldReflectionProbes& source, target::GfxWorldReflectionProbes& result, utils::memory::allocator& allocator)
		{
			result.imageCount = source.unknown8;
			result.images = image_references(source.unknown10, source.unknown8, allocator);

			result.probeCount = source.unknown4;
			if (source.unknown18 && source.unknown4)
			{
				const auto probes = allocator.allocate_array<target::GfxWorldReflectionProbe>(source.unknown4);
				for (auto i = 0u; i < source.unknown4; i++)
				{
					const auto& probe = source.unknown18[i];
					auto& converted = probes[i];
					std::memcpy(converted.unknown0, probe.unknown0, sizeof(converted.unknown0));
					std::memcpy(converted.origin, probe.origin, sizeof(converted.origin));
					std::memcpy(converted.angles, probe.angles, sizeof(converted.angles));
					converted.startInstance = probe.startInstance;
					converted.endInstance = probe.endInstance;
					converted.probeRelightingIndex = probe.probeRelightingIndex;
					converted.unknown2E = probe.unknown2E;
					converted.probeImageIndirection = convert_probe_image_indirection(probe.probeImageIndirection);
				}
				result.probes = reinterpret_cast<unsigned char*>(probes);
			}

			result.unknown48Count = source.unknown20;
			result.unknown10 = copy_bytes<unsigned char>(source.unknown28, 0x1C * source.unknown20, allocator);
			result.unknown18 = copy_bytes<unsigned char>(source.unknown30, 0x28 * source.unknown20, allocator);
			result.unknown4CCount = source.unknown38;
			result.unknown28 = copy_bytes<unsigned short>(source.unknown40, 2 * source.unknown38, allocator);
			result.unknown50Count = source.unknown48;
			result.unknown20 = image_references(source.unknown50, source.unknown48, allocator);
			result.unknown38 = copy_bytes<unsigned char>(source.unknown78, 0x90 * source.unknown4, allocator);
			convert_probe_volumes(source, result, allocator);

			result.unknown5C = 4000.0f; // TODO: stock T10 value (4 of 4 maps)
			result.unknown60 = 6000.0f;
			result.unknown64 = 31500.0f;
			result.transientImages = source.transientImages;
			result.unknown69 = true;
		}

		std::uint64_t stream_key(const unsigned int size, const unsigned int flags)
		{
			return static_cast<std::uint64_t>(size) | (static_cast<std::uint64_t>(flags) << 32);
		}

		bool dump_stream(const std::uint64_t key, const std::string& owner)
		{
			const auto blob = zonetool::jup::xpak::read(key);
			if (!blob)
			{
				ZONETOOL_WARNING("%s: stream %016llX is not on disk", owner.data(), key);
				return false;
			}

			const auto path = filesystem::get_dump_path() + zonetool::xpak::get_entry_name(key);
			if (!utils::io::write_file(path, *blob))
			{
				ZONETOOL_WARNING("%s: cannot write stream \"%s\"", owner.data(), path.data());
				return false;
			}
			return true;
		}

		target::GfxTransientReflectionProbes* convert_transient_reflection_probes(const GfxTransientReflectionProbes& source, const std::string& zone_name, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::GfxTransientReflectionProbes>();
			result->probeCount = source.probeCount;
			result->unknown2 = source.unknown2;
			result->instances = copy_array(source.instances, source.probeCount, allocator);
			if (source.probes && source.probeCount)
			{
				const auto* records = reinterpret_cast<const target::GfxReflectionProbeRecord*>(source.probes);
				result->probes = allocator.allocate_array<target::GfxTransientReflectionProbe>(source.probeCount);
				for (auto i = 0u; i < source.probeCount; i++)
				{
					std::memcpy(result->probes[i].unknown0, &records[i], sizeof(result->probes[i].unknown0));
					result->probes[i].unknownF8 = 300.0f; // TODO: stock T10 value (144 of 144 probes)
				}
			}

			if (!source.buckets || !source.bucketCount)
			{
				return result;
			}

			result->bucketCount = source.bucketCount;
			result->buckets = allocator.allocate_array<target::GfxReflectionProbeBucket>(source.bucketCount);
			for (auto i = 0u; i < source.bucketCount; i++)
			{
				const auto& bucket = source.buckets[i];
				auto& converted = result->buckets[i];
				static_assert(sizeof(converted) == sizeof(bucket));
				std::memcpy(&converted, &bucket, sizeof(converted));
				converted.pixels = nullptr;
				converted.format = 0x31; // stock value
				if (bucket.flags & 0x80000000u)
				{
					converted.pixels = copy_array(bucket.pixels, bucket.size, allocator);
				}
				else
				{
					dump_stream(stream_key(bucket.size, bucket.flags), "gfxworldtransientzone \"" + zone_name + "\"");
				}
			}
			return result;
		}

		target::Bounds make_bounds(const float (&mins)[3], const float (&maxs)[3])
		{
			target::Bounds result{};
			for (auto axis = 0u; axis < 3; axis++)
			{
				result.midPoint[axis] = (mins[axis] + maxs[axis]) * 0.5f;
				result.halfSize[axis] = (maxs[axis] - mins[axis]) * 0.5f;
			}
			return result;
		}

		target::Bounds* make_umbra_tile_bounds(const target::GfxWorldUmbraData& data, utils::memory::allocator& allocator)
		{
			constexpr auto outer_tiles = 8u;
			constexpr auto tiles_per_side = 16u;
			const auto tile_size = static_cast<float>(data.tileSize);
			const auto grid_half_size = tile_size * tiles_per_side * 0.5f;

			float world_mins[3] = {-grid_half_size, -grid_half_size, 0.0f};
			float world_maxs[3] = {grid_half_size, grid_half_size, 0.0f};
			for (auto i = 0u; i < data.boundsCount; i++)
			{
				for (auto axis = 0u; axis < 3; axis++)
				{
					world_mins[axis] = std::min(world_mins[axis], data.bounds[i].midPoint[axis] - data.bounds[i].halfSize[axis]);
					world_maxs[axis] = std::max(world_maxs[axis], data.bounds[i].midPoint[axis] + data.bounds[i].halfSize[axis]);
				}
			}

			const float edges_x[4] = {world_mins[0], -grid_half_size, grid_half_size, world_maxs[0]};
			const float edges_y[4] = {world_mins[1], -grid_half_size, grid_half_size, world_maxs[1]};
			const auto result = allocator.allocate_array<target::Bounds>(static_cast<std::size_t>(data.tileCount));
			for (auto i = 0u; i < outer_tiles; i++)
			{
				const auto cell = i < 4 ? i : i + 1; // the grid is the middle cell
				const auto x = cell % 3;
				const auto y = cell / 3;
				result[i] = make_bounds({edges_x[x], edges_y[y], world_mins[2]}, {edges_x[x + 1], edges_y[y + 1], world_maxs[2]});
			}

			for (auto i = 0u; i < tiles_per_side * tiles_per_side; i++)
			{
				const auto x = static_cast<float>(i % tiles_per_side) * tile_size - grid_half_size;
				const auto y = static_cast<float>(i / tiles_per_side) * tile_size - grid_half_size;
				result[outer_tiles + i] = make_bounds({x, y, world_mins[2]}, {x + tile_size, y + tile_size, world_maxs[2]});
			}
			return result;
		}

		std::vector<unsigned int> make_umbra_objects(const std::span<const unsigned int> source, const terrain_surfaces::world_terrain* terrain)
		{
			std::vector result(source.begin(), source.end());
			if (!terrain)
			{
				return result;
			}

			const auto added = static_cast<unsigned int>(terrain->surfaces.size());
			for (auto& object : result)
			{
				object += object >> 28 == target::UMBRA_USER_ID_SURFACE >> 28 && object >= terrain->first_surface ? added : 0;
			}

			for (auto i = 0u; i < added; i++)
			{
				result.push_back(target::UMBRA_USER_ID_SURFACE | (terrain->first_surface + i));
			}
			return result;
		}

		target::GfxWorldUmbraData* convert_umbra_data(const GfxWorldUnknown2398& source, const unsigned int tome_count, const terrain_surfaces::world_terrain* terrain,
			utils::memory::allocator& allocator)
		{
			if (!source.unknown8 || !source.unknown10 || !source.unknown0 || tome_count != std::size(source.unknown28))
			{
				ZONETOOL_WARNING("gfxworld: umbra tiles with %u tomes and %u objects are not converted", tome_count, source.unknown0);
				return nullptr;
			}

			const auto* source_bounds = reinterpret_cast<const unsigned short*>(source.unknown10);
			auto objects = make_umbra_objects({reinterpret_cast<const unsigned int*>(source.unknown8), source.unknown0}, terrain);
			std::vector object_bounds(source_bounds, source_bounds + source.unknown0);
			object_bounds.resize(objects.size());
			const auto object_count = static_cast<unsigned short>(objects.size());
			if (object_count != objects.size())
			{
				ZONETOOL_ERROR("gfxworld: %zu umbra objects do not fit the tile lists", objects.size());
				return nullptr;
			}

			std::vector<unsigned short> order(object_count);
			std::iota(order.begin(), order.end(), static_cast<unsigned short>(0));
			std::ranges::stable_sort(order, {}, [&](const unsigned short index)
			{
				return objects[index];
			});

			const auto result = allocator.allocate<target::GfxWorldUmbraData>();
			result->objectCount = object_count;
			result->objects = allocator.allocate_array<unsigned int>(object_count);
			result->objectBounds = allocator.allocate_array<unsigned short>(object_count);
			std::vector<unsigned short> remap(object_count);
			unsigned short type_counts[std::size(result->typeEnds)]{};
			for (unsigned short i = 0; i < object_count; i++)
			{
				const auto object = objects[order[i]];
				result->objects[i] = object;
				result->objectBounds[i] = object_bounds[order[i]];
				remap[order[i]] = i;
				if (const auto type = object >> 28; type < std::size(type_counts))
				{
					type_counts[type]++;
				}
			}

			unsigned short type_end{};
			for (auto i = 0u; i < std::size(type_counts); i++)
			{
				type_end = static_cast<unsigned short>(type_end + type_counts[i]);
				result->typeEnds[i] = type_end;
			}

			result->boundsCount = source.unknown18;
			result->bounds = copy_bytes<target::Bounds>(source.unknown20, source.unknown18 * sizeof(target::Bounds), allocator);
			result->objectBitCount = object_count;
			result->objectBitsCount = (object_count + 31u) / 32u;
			result->objectBits = allocator.allocate_array<unsigned int>(result->objectBitsCount);
			std::memcpy(&result->tileSize, source.unknown10A8, sizeof(result->tileSize));
			result->tileCount = tome_count;
			result->tileBounds = make_umbra_tile_bounds(*result, allocator);

			for (auto i = 0u; i < std::size(source.unknown28); i++)
			{
				const auto& list = source.unknown28[i];
				const auto* source_indices = reinterpret_cast<const unsigned short*>(list.unknown8);
				std::vector<unsigned short> indices(source_indices, source_indices + (source_indices ? list.unknown0 : 0));
				for (auto j = 0u; terrain && j < terrain->surfaces.size(); j++)
				{
					if (terrain_surfaces::overlaps(terrain->surfaces[j], reinterpret_cast<const Bounds&>(result->tileBounds[i])))
					{
						indices.push_back(static_cast<unsigned short>(source.unknown0 + j));
					}
				}

				std::ranges::transform(indices, indices.begin(), [&](const unsigned short index) { return remap.at(index); });
				std::ranges::sort(indices);
				auto& converted = result->tileObjects[i];
				converted.count = static_cast<unsigned short>(indices.size());
				converted.indices = copy_array(indices.data(), indices.size(), allocator);
			}

			const auto gates = allocator.allocate<target::GfxWorldUmbraGates>();
			result->gates = gates;
			gates->unknown30Count = type_counts[0]; // sub_69A1750
			gates->unknown34Count = type_counts[1];
			gates->unknown38Count = type_counts[4];
			gates->unknown3CCount = type_counts[5];
			gates->unknown40Count = type_counts[3];
			gates->unknown44Count = type_counts[6];
			gates->unknown0 = allocator.allocate_array<unsigned int>(gates->unknown30Count);
			gates->unknown8 = allocator.allocate_array<unsigned short>(gates->unknown34Count);
			gates->unknown10 = allocator.allocate_array<unsigned short>(gates->unknown38Count);
			gates->unknown18 = allocator.allocate_array<unsigned int>(gates->unknown3CCount);
			gates->unknown20 = allocator.allocate_array<unsigned int>(gates->unknown40Count);
			gates->unknown28 = allocator.allocate_array<unsigned int>(gates->unknown44Count);
			return result;
		}

		void convert_umbra(const GfxWorldUmbra& umbra, const terrain_surfaces::world_terrain* terrain, target::GfxWorldUmbra& result,
			utils::memory::allocator& allocator)
		{
			if (umbra.gateCount)
			{
				ZONETOOL_WARNING("gfxworld: %u umbra gates are not converted", umbra.gateCount);
			}

			if (umbra.unknown20)
			{
				result.data = convert_umbra_data(*umbra.unknown20, umbra.tomeCount, terrain, allocator);
			}

			if (!umbra.tomes || !umbra.tomeCount)
			{
				return;
			}

			result.tomeCount = umbra.tomeCount;
			result.tomes = allocator.allocate_array<target::GfxUmbraTome*>(umbra.tomeCount);
			for (auto i = 0u; i < umbra.tomeCount; i++)
			{
				result.tomes[i] = umbra.tomes[i] ? name_reference<target::GfxUmbraTome>(umbra.tomes[i]->name.value, allocator) : nullptr;
			}
		}

		void convert_stream_load_def(const GfxWorldGpuBuffer& source, target::GfxShaderLoadDef& result, const std::string& world_name, utils::memory::allocator& allocator)
		{
			if (source.flags & 0x80000000u)
			{
				result.program = copy_bytes<char>(source.data, source.size, allocator);
				result.programSize = source.size;
				result.flags = static_cast<target::GfxShaderLoadDefFlags>(source.flags);
				return;
			}

			const auto key = stream_key(source.size, source.flags);
			if (!key || !dump_stream(key, "gfxworld \"" + world_name + "\""))
			{
				return;
			}

			result.programSize = source.size;
			result.flags = static_cast<target::GfxShaderLoadDefFlags>(source.flags);
		}

		std::optional<std::string> convert_stream_tree_grid_blob(const std::string& data, const std::string& world_name)
		{
			constexpr std::size_t header_size = 0x70;
			if (data.size() < header_size)
			{
				return {};
			}

			unsigned int counts[5]{};
			std::memcpy(counts, data.data() + 0x58, sizeof(counts));
			const auto prefix_size = header_size + static_cast<std::size_t>(counts[0]) * 0x2C +
				static_cast<std::size_t>(counts[1]) * 4 + static_cast<std::size_t>(counts[2]) * 4;
			const auto src_bounds_size = static_cast<std::size_t>(counts[3]) * 12;
			const auto tail_size = static_cast<std::size_t>(counts[4]) * 2 + static_cast<std::size_t>(counts[3]);
			if (data.size() < prefix_size + src_bounds_size + tail_size)
			{
				ZONETOOL_WARNING("gfxworld \"%s\": stream tree grid blob is too small (%zu bytes)", world_name.data(), data.size());
				return {};
			}

			std::string result;
			result.reserve(((prefix_size + static_cast<std::size_t>(counts[3]) * 24 + tail_size) + 15) & ~std::size_t{15});
			result.append(data.data(), prefix_size);

			const char zero_half_size[12]{};
			for (auto i = 0u; i < counts[3]; i++)
			{
				result.append(data.data() + prefix_size + static_cast<std::size_t>(i) * 12, 12);
				result.append(zero_half_size, sizeof(zero_half_size));
			}

			result.append(data.data() + prefix_size + src_bounds_size, tail_size);
			if (const auto rem = result.size() & 15)
			{
				result.append(16 - rem, '\0');
			}

			return result;
		}

		void convert_stream_tree_grid_load_def(const GfxWorldGpuBuffer& source, target::GfxShaderLoadDef& result, const std::string& world_name, utils::memory::allocator& allocator)
		{
			if (source.flags & 0x80000000u)
			{
				if (!source.data || !source.size)
				{
					return;
				}

				const std::string blob(reinterpret_cast<const char*>(source.data), source.size);
				if (const auto converted = convert_stream_tree_grid_blob(blob, world_name))
				{
					result.program = copy_bytes<char>(converted->data(), converted->size(), allocator);
					result.programSize = static_cast<unsigned int>(converted->size());
					result.flags = static_cast<target::GfxShaderLoadDefFlags>(source.flags);
				}
				return;
			}

			const auto source_key = stream_key(source.size, source.flags);
			if (!source_key)
			{
				return;
			}

			const auto blob = zonetool::jup::xpak::read(source_key);
			if (!blob)
			{
				ZONETOOL_WARNING("gfxworld \"%s\": stream tree grid blob %016llX is not on disk", world_name.data(), source_key);
				return;
			}

			const auto converted = convert_stream_tree_grid_blob(*blob, world_name);
			if (!converted)
			{
				return;
			}

			const auto key = zonetool::xpak::make_key(*converted);
			const auto path = filesystem::get_dump_path() + zonetool::xpak::get_entry_name(key);
			if (!utils::io::write_file(path, *converted))
			{
				ZONETOOL_WARNING("gfxworld \"%s\": cannot write stream tree grid blob \"%s\"", world_name.data(), path.data());
				return;
			}

			result.programSize = static_cast<unsigned int>(key);
			result.flags = static_cast<target::GfxShaderLoadDefFlags>(key >> 32);
		}

		void convert_shaders(const GfxWorldUnknown23A0& source, target::GfxWorldShaders& result, const std::string& world_name, utils::memory::allocator& allocator)
		{
			result.loadDefCount = source.unknown18;
			if (source.unknown0 && source.unknown18)
			{
				result.loadDefs = allocator.allocate_array<target::GfxWorldShaderLoadDef>(source.unknown18);
				for (auto i = 0u; i < source.unknown18; i++)
				{
					const auto& src_def = source.unknown0[i];
					auto& dst_def = result.loadDefs[i];
					convert_stream_load_def(src_def.unknown0, dst_def.loadDef, world_name, allocator);
					const auto count10 = static_cast<std::size_t>(src_def.unknown1C) + src_def.unknown1E;
					dst_def.unknown10 = copy_bytes<unsigned char>(src_def.unknown10, count10 * 8, allocator);
					std::memcpy(dst_def.unknown18, src_def.unknown18, sizeof(dst_def.unknown18));
					dst_def.unknown1CCount = src_def.unknown1C;
					dst_def.unknown1ECount = src_def.unknown1E;
					std::memcpy(dst_def.unknown20, src_def.unknown20, sizeof(dst_def.unknown20));
				}
			}

			result.materialCount = source.unknown1C;
			result.materials = asset_references<target::Material>(source.unknown8, source.unknown1C, allocator);
			result.imageCount = source.unknown20;
			result.images = image_references(source.unknown10, source.unknown20, allocator);
			std::memcpy(result.unknown24, source.unknown24, sizeof(result.unknown24));

			convert_stream_load_def(source.unknown28.unknown0, result.loadDef, world_name, allocator);
			const auto count38 = static_cast<std::size_t>(source.unknown28.unknown18) + source.unknown28.unknown1A;
			result.unknown38 = copy_bytes<unsigned char>(source.unknown28.unknown10, count38 * 8, allocator);
			result.unknown40Count = source.unknown28.unknown18;
			result.unknown42Count = source.unknown28.unknown1A;
			std::memcpy(result.unknown44, source.unknown28.unknown1C, sizeof(source.unknown28.unknown1C));
			std::memcpy(result.unknown44 + sizeof(source.unknown28.unknown1C), source.unknown48, sizeof(source.unknown48));
		}

		void convert_model_resources(const GfxWorldUnknown2408& source, target::GfxWorldModelResources& result, const std::string& world_name, utils::memory::allocator& allocator)
		{
			result.loadDefCount = source.unknown44;
			if (source.unknown0 && source.unknown44)
			{
				result.loadDefs = allocator.allocate_array<target::GfxShaderLoadDef>(source.unknown44);
				for (auto i = 0u; i < source.unknown44; i++)
				{
					convert_stream_tree_grid_load_def(source.unknown0[i], result.loadDefs[i], world_name, allocator);
				}
			}

			result.materialCount = source.unknown4C;
			result.materials = asset_references<target::Material>(source.unknown8, source.unknown4C, allocator);
			result.imageCount = source.unknown50;
			result.images = image_references(source.unknown10, source.unknown50, allocator);
			result.modelCount = source.unknown54;
			if (source.unknown18 && source.unknown54)
			{
				result.models = allocator.allocate_array<target::XModel*>(source.unknown54);
				for (auto i = 0u; i < source.unknown54; i++)
				{
					result.models[i] = source.unknown18[i] ? xmodel::reference(source.unknown18[i], allocator) : nullptr;
				}
			}
			result.unknown58Count = source.unknown58;
			result.unknown20 = copy_bytes<unsigned short>(source.unknown20, source.unknown58 * sizeof(unsigned short), allocator);
			std::memcpy(result.unknown28, source.unknown28, sizeof(result.unknown28));
			std::memcpy(result.unknown48, source.unknown48, sizeof(result.unknown48));
			std::memcpy(result.unknown5C, source.unknown5C, sizeof(result.unknown5C));
		}

		struct smodel_material_info
		{
			bool transparent;
			bool alpha_test;
			bool decal;
		};

		std::vector<smodel_material_info> inspect_static_model_materials(const GfxWorldStaticModels& smodels)
		{
			std::vector<smodel_material_info> info(smodels.materialCount);
			for (auto i = 0u; smodels.materials && i < smodels.materialCount; i++)
			{
				auto* mat = smodels.materials[i];
				if (!mat)
				{
					continue;
				}

				if (auto* loaded = static_cast<Material*>(db_find_asset(ASSET_TYPE_MATERIAL, get_asset_name(ASSET_TYPE_MATERIAL, mat))))
				{
					mat = loaded;
				}

				const auto flags = material::target_techset_flags(mat);
				info[i].alpha_test = (flags & target::TECHSET_FLAG_ALPHA_TEST) != 0;
				info[i].transparent = mat->cameraRegion == CAMERA_REGION_LIT_TRANS || mat->cameraRegion == CAMERA_REGION_EMISSIVE;
				info[i].decal = mat->cameraRegion == CAMERA_REGION_LIT_DECAL;

				const auto* techset = mat->techniqueSet;
				if (techset && !techset->maskedTechniques)
				{
					techset = static_cast<const MaterialTechniqueSet*>(db_find_asset(ASSET_TYPE_TECHNIQUE_SET, get_asset_name(ASSET_TYPE_TECHNIQUE_SET, techset)));
				}

				for (std::size_t t = 0; techset && techset->maskedTechniques && t < get_technique_count(techset); t++)
				{
					const auto* technique = techset->maskedTechniques[t];
					if (!technique)
					{
						continue;
					}

					const auto slot = get_technique_type(techset, t).value();
					if (slot >= TECHNIQUE_SLOT_LIT && slot <= TECHNIQUE_SLOT_LIT_LAST && static_cast<unsigned int>(technique->stateBits.blendBits) != 0)
					{
						info[i].transparent = true;
					}

					if ((technique->stateBits.depthStencilRasterizerBits & GFX_RASTERIZER_OFFSET_MASK) == GFX_RASTERIZER_OFFSET_DECAL)
					{
						info[i].decal = true;
					}
				}
			}

			return info;
		}

		target::GfxWorldStaticModelCollection* convert_static_model_collections(const GfxWorld* world, utils::memory::allocator& allocator)
		{
			const auto& smodels = world->smodels;
			const auto source = reinterpret_cast<const GfxStaticModelCollection*>(smodels.collections);
			if (!source || !smodels.collectionCount)
			{
				return nullptr;
			}

			auto splined_surfaces = 0u;
			const auto expansions = reinterpret_cast<const GfxWorldStaticModelExpansion*>(smodels.smodelExpansionData);
			const auto result = allocator.allocate_array<target::GfxWorldStaticModelCollection>(smodels.collectionCount);
			for (auto i = 0u; i < smodels.collectionCount; i++)
			{
				result[i].firstInstance = source[i].firstInstance;
				result[i].instanceCount = source[i].instanceCount;
				result[i].smodelIndex = source[i].smodelIndex;
				result[i].transientGfxWorldPlaced = source[i].transientGfxWorldPlaced;
				result[i].clutterIndex = source[i].clutterIndex;
				result[i].flags = source[i].flags;
				if (!(result[i].flags & target::STATIC_MODEL_COLLECTION_FLAG_CLUTTER))
				{
					result[i].flags |= target::STATIC_MODEL_COLLECTION_FLAG_SUN_SHADOW;
				}

				result[i].pad = source[i].pad;
				if (source[i].flags & STATIC_MODEL_COLLECTION_FLAG_SPLINED)
				{
					result[i].unknown10 = splined_surfaces;
					splined_surfaces += source[i].instanceCount * expansions[source[i].smodelIndex].numSurfs;
				}
			}

			return result;
		}

		target::GfxWorldStaticModelIndirection* convert_static_model_indirection(const GfxWorldStaticModels& smodels, utils::memory::allocator& allocator)
		{
			const auto source = reinterpret_cast<const GfxModelStaticIndirection*>(smodels.modelStaticIndirection);
			if (!source || !smodels.instanceCount)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::GfxWorldStaticModelIndirection>(smodels.instanceCount);
			for (auto i = 0u; i < smodels.instanceCount; i++)
			{
				auto& indirection = result[i].indirection;
				indirection.lightingInstance = std::min(source[i].lightingInstanceIndirection, 0x1FFFFFu);
				indirection.splineInstance = source[i].splinedModelInstanceIndex;
				indirection.transientZone = source[i].worldTransient;
				result[i].unknown8 = 0xFFFF0000; // TODO: stock T10 value (99.9% of instances)
			}

			return result;
		}

		target::GfxWorldStaticModelExpansion* convert_static_model_expansion(const GfxWorldStaticModels& smodels, utils::memory::allocator& allocator)
		{
			const auto source = reinterpret_cast<const GfxWorldStaticModelExpansion*>(smodels.smodelExpansionData);
			if (!source || !smodels.modelCount)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::GfxWorldStaticModelExpansion>(smodels.modelCount);
			for (auto i = 0u; i < smodels.modelCount; i++)
			{
				const auto& model = source[i];
				auto& expansion = result[i];
				const auto lod_count = std::min(static_cast<unsigned int>(model.numLods >> 4), static_cast<unsigned int>(std::size(expansion.lodInfo)));

				expansion.firstStaticModelSurfaceIndex = model.firstStaticModelSurfaceIndex;
				expansion.numLods = model.numLods;
				expansion.numSurfs = model.numSurfs;
				std::memcpy(&expansion.modelBounds, &model.modelBounds, sizeof(expansion.modelBounds));

				auto surface = 0u;
				for (auto lod = 0u; lod < lod_count; lod++)
				{
					const auto stored = lod < std::size(model.lodInfo);
					expansion.lodInfo[lod].surfOffset = static_cast<unsigned short>(stored ? model.lodInfo[lod].surfOffset : surface);
					expansion.lodInfo[lod].surfCount = static_cast<unsigned short>(stored ? model.lodInfo[lod].surfCount : model.numSurfs - surface);
					surface = expansion.lodInfo[lod].surfOffset + expansion.lodInfo[lod].surfCount;

					for (auto& distances : expansion.lodDist)
					{
						distances[lod] = model.lodDist[lod + 1]; // TODO: the 3 distance sets of T10 are equal in some stock models
					}
				}
			}

			return result;
		}

		std::vector<unsigned int> get_deform_types(const GfxWorldStaticModels& smodels)
		{
			constexpr std::pair<std::uint64_t, unsigned int> deform_types[]
			{
				{target::TECHSET_FLAG_UNKNOWN_0, target::SMODEL_SURF_EMIT_UNKNOWN_1000},
				{target::TECHSET_FLAG_WIND, target::SMODEL_SURF_EMIT_WIND},
				{target::TECHSET_FLAG_UNKNOWN_13, target::SMODEL_SURF_EMIT_UNKNOWN_4000},
				{target::TECHSET_FLAG_UNKNOWN_38, target::SMODEL_SURF_EMIT_UNKNOWN_2000},
				{target::TECHSET_FLAG_UNKNOWN_46, target::SMODEL_SURF_EMIT_UNKNOWN_8000},
			};

			std::vector<unsigned int> result(smodels.materialCount);
			for (auto i = 0u; smodels.materials && i < smodels.materialCount; i++)
			{
				const auto flags = smodels.materials[i] ? material::target_techset_flags(smodels.materials[i]) : 0;
				for (const auto& [techset_flag, emit_flag] : deform_types)
				{
					result[i] |= flags & techset_flag ? emit_flag : 0;
				}
			}

			return result;
		}

		target::GfxWorldStaticModelSurfMaterial* convert_static_model_surface_materials(const GfxWorldStaticModels& smodels,
			const std::vector<smodel_material_info>& info, std::vector<bool>& decal_flags, utils::memory::allocator& allocator)
		{
			const auto source = reinterpret_cast<const GfxSModelSurfMatIndirection*>(smodels.smodelSurfMatIndirection);
			if (!source || !smodels.surfaceCount)
			{
				return nullptr;
			}

			const auto deform_types = get_deform_types(smodels);
			const auto result = allocator.allocate_array<target::GfxWorldStaticModelSurfMaterial>(smodels.surfaceCount);
			for (auto i = 0u; i < smodels.surfaceCount; i++)
			{
				const auto mat_index = source[i].smodelMaterialIndex;
				const auto has_info = mat_index < info.size();
				if (has_info && (source[i].cullType & target::SMODEL_SURF_CULL_DECAL_DEPTH_BIAS))
				{
					decal_flags[mat_index] = true;
				}

				auto cull = static_cast<unsigned char>((source[i].cullType & ~target::SMODEL_SURF_CULL_DECAL_DEPTH_BIAS) | 0x80u);
				unsigned char unknown3 = 0;
				if (has_info && info[mat_index].transparent)
				{
					cull &= ~static_cast<unsigned char>(target::SMODEL_SURF_CULL_SMALL_TRIANGLE);
					unknown3 = 0;
				}
				else if (cull & target::SMODEL_SURF_CULL_SMALL_TRIANGLE)
				{
					unknown3 = has_info && info[mat_index].alpha_test ? 1 : 3;
				}

				result[i].smodelMaterialIndex = mat_index;
				result[i].cullType = cull;
				result[i].unknown3 = unknown3;
				result[i].emitType = source[i].emitType & target::SMODEL_SURF_EMIT_VIEWS;
				if (mat_index < deform_types.size())
				{
					result[i].emitType |= deform_types[mat_index];
				}
			}

			return result;
		}

		unsigned int rescale(const std::uint64_t value, const unsigned int from, const unsigned int to)
		{
			return static_cast<unsigned int>((value * to + from / 2) / from);
		}

		unsigned char* convert_spline_palettes(const GfxSplinePalettes& source, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::GfxSplinePalettes>();
			std::ranges::copy(source.scales, result->scales);
			std::ranges::copy(source.offsets, result->offsets);
			std::copy(std::begin(source.unknown2000) + 1, std::end(source.unknown2000), result->unknown4000 + 1);
			std::ranges::copy(source.unknown2200, result->unknown4000 + 0x80);
			std::ranges::copy(source.unknown2400, result->unknown4000 + 0x180);
			std::ranges::copy(source.lodDistances, result->lodDistances);
			std::memcpy(&result->twistRange, &source.twistRange, sizeof(result->twistRange));
			std::ranges::copy(source.ranges, result->ranges);
			return reinterpret_cast<unsigned char*>(result);
		}

		unsigned char* convert_spline_clusters(const unsigned char* source, const unsigned int count, utils::memory::allocator& allocator)
		{
			const auto clusters = reinterpret_cast<const GfxSplineCluster*>(source);
			if (!clusters || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::GfxSplineCluster>(count);
			for (auto i = 0u; i < count; i++)
			{
				const auto& from = clusters[i];
				auto& to = result[i];
				to.unknown0 = from.unknown0;
				to.surfaceIndex = rescale(from.surfaceIndex, 0xFFFF, 0xFFFFF);
				to.lodDistance = from.lodDistance;
				to.unknown4 = from.unknown4;
				to.segmentCount = from.unknown4_14 & ~1u; // TODO: count for each cluster
				to.unknown4_23 = from.unknown4_22;
				to.unknown4_26 = from.unknown4_22 >> 3;
				to.transformIndex = from.transformIndex;
				to.twist = from.twist;
				const auto index_offset = from.indexOffset >> 1 | from.unknown0_24 << 25;
				to.windIndex = index_offset;
				to.indexOffset = index_offset >> 5;
				to.unknownC_24 = index_offset >> 24;
				to.scaleIndex = from.scaleIndex;
				to.offsetIndex = from.offsetIndex;
			}

			return reinterpret_cast<unsigned char*>(result);
		}

		unsigned char* convert_spline_transforms(const unsigned char* source, const unsigned int count, utils::memory::allocator& allocator)
		{
			const auto transforms = reinterpret_cast<const GfxSplineTransform*>(source);
			if (!transforms || !count)
			{
				return nullptr;
			}

			const auto result = allocator.allocate_array<target::GfxSplineTransform>(count);
			for (auto i = 0u; i < count; i++)
			{
				const auto& from = transforms[i];
				auto& to = result[i];
				std::memcpy(&to, from.unknown0, sizeof(from.unknown0));
				to.unknown24 = from.unknown24_0;
				to.unknown28_0 = from.unknown28_0;
				to.tangentX = from.tangentX;
				to.unknown2C_0 = from.unknown2C_0 | from.unknown40_0 << 18;
				to.tangentY = from.tangentY;
				std::ranges::copy(from.unknown30, to.unknown30);
				to.unknown3C_0 = from.unknown3C_0;
				to.tangentZ = from.tangentZ;
				to.unknown40[0] = rescale(from.unknown24_20, 0xFFF, 0xFFFF) | rescale(from.unknown28_20, 0xFFF, 0xFFFF) << 16;
				std::ranges::copy(from.unknown44, to.unknown40 + 1);
				to.unknown40[5] = rescale(from.unknown2C_18, 0x3FFF, 0xFFFF) | rescale(from.unknown3C_20, 0xFFF, 0xFFFF) << 16;
			}

			return reinterpret_cast<unsigned char*>(result);
		}

		std::vector<const XSurface*> get_model_surfaces(const XModel* model, std::vector<unsigned int>& lod_clusters)
		{
			std::vector<const XSurface*> result;
			for (auto i = 0u; model && i < model->numLods; i++)
			{
				const auto& lod = model->lodInfo[i];
				if (!lod.modelSurfs || !lod.modelSurfs->surfs)
				{
					return {};
				}

				auto& clusters = lod_clusters.emplace_back();
				for (auto j = 0u; j < lod.modelSurfs->numsurfs; j++)
				{
					clusters += lod.modelSurfs->surfs[j].triClusterCount;
					result.push_back(&lod.modelSurfs->surfs[j]);
				}
			}

			return result;
		}

		void convert_spline_surface_instances(const GfxWorldStaticModels& smodels, target::GfxWorldStaticModels& result, utils::memory::allocator& allocator)
		{
			const auto collections = reinterpret_cast<const GfxStaticModelCollection*>(smodels.collections);
			const auto expansions = reinterpret_cast<const GfxWorldStaticModelExpansion*>(smodels.smodelExpansionData);
			std::vector<target::GfxWorldStaticModelLodInstance> instances;
			for (auto i = 0u; i < smodels.collectionCount; i++)
			{
				const auto& collection = collections[i];
				if (!(collection.flags & STATIC_MODEL_COLLECTION_FLAG_SPLINED))
				{
					continue;
				}

				const auto* model = smodels.models[collection.smodelIndex].unknown0;
				const auto& expansion = expansions[collection.smodelIndex];
				std::vector<unsigned int> lod_clusters;
				const auto surfaces = get_model_surfaces(model, lod_clusters);
				if (surfaces.size() != expansion.numSurfs)
				{
					ZONETOOL_WARNING("spline model \"%s\" has %zu surfaces, the world has %u", model ? model->name : "", surfaces.size(), static_cast<unsigned int>(expansion.numSurfs));
				}

				for (auto surface = 0u; surface < expansion.numSurfs; surface++)
				{
					for (auto instance = 0u; instance < collection.instanceCount; instance++)
					{
						auto& entry = instances.emplace_back();
						entry.instanceIndex = collection.firstInstance + instance;
						entry.surfaceIndex = expansion.firstStaticModelSurfaceIndex + surface;
						if (surface < surfaces.size())
						{
							entry.vertCount = surfaces[surface]->vertCount;
							entry.hasTension = (surfaces[surface]->flags & SURF_FLAG_TENSION) != 0;
						}
					}
				}

				result.unknown40 += collection.instanceCount * (lod_clusters.empty() ? 0u : std::ranges::max(lod_clusters)); // TODO: 8% under stock in one map
			}

			result.unknown3CCount = static_cast<unsigned int>(instances.size());
			result.unknown54D0 = copy_bytes<unsigned char>(instances.data(), instances.size() * sizeof(instances[0]), allocator);
		}

		void convert_splines(const GfxWorld* world, target::GfxWorldStaticModels& result, utils::memory::allocator& allocator)
		{
			const auto& smodels = world->smodels;
			if (!smodels.palettes || !smodels.paletteCount)
			{
				return;
			}

			result.paletteCount = smodels.paletteCount;
			result.palettes = convert_spline_palettes(*reinterpret_cast<const GfxSplinePalettes*>(smodels.palettes), allocator);
			std::memcpy(&result.unknown178.palettes, result.palettes, sizeof(result.unknown178.palettes));
			result.runtimeQueue0Count = smodels.runtimeQueue0Count;
			result.runtimeQueue1Count = smodels.runtimeQueue1Count;
			result.runtimeQueue2Count = smodels.runtimeQueue2Count;
			result.unknown5490 = convert_spline_clusters(smodels.runtimeQueue0, smodels.runtimeQueue0Count, allocator);
			result.unknown54A0 = convert_spline_clusters(smodels.runtimeQueue1, smodels.runtimeQueue1Count, allocator);
			result.unknown54B0 = convert_spline_transforms(smodels.runtimeQueue2, smodels.runtimeQueue2Count, allocator);
			result.unknown54C0 = copy_bytes<unsigned char>(smodels.unknown170, smodels.runtimeQueue0Count * sizeof(Bounds), allocator);
			convert_spline_surface_instances(smodels, result, allocator);
			result.unknown54D8Count = 1;
			result.unknown54E0 = reinterpret_cast<unsigned char*>(allocator.allocate<target::GfxWorldStaticModelWind>());
		}

		void convert_clutter_collections(const GfxWorld* world, target::GfxWorldStaticModels& result, utils::memory::allocator& allocator)
		{
			const auto& smodels = world->smodels;
			if (!smodels.clutterCollectionCount || !smodels.clutterCollections)
			{
				return;
			}

			const auto* terrain = static_cast<const StTerrain*>(db_find_asset(ASSET_TYPE_ST_TERRAIN, xhash_name(world->name)));
			if (!terrain || !st_terrain::is_supported(terrain)) // T10 reads the clutter layers of StTerrain (0x68FEFB0)
			{
				ZONETOOL_WARNING("gfxworld \"%016llX\": %u clutter collections are dropped, stterrain is not converted", world->name.value, smodels.clutterCollectionCount);
				return;
			}

			const auto* source = reinterpret_cast<const GfxClutterCollection*>(smodels.clutterCollections);
			auto* collections = allocator.allocate_array<target::GfxClutterCollection>(smodels.clutterCollectionCount);
			for (auto i = 0u; i < smodels.clutterCollectionCount; i++)
			{
				collections[i].maxInstanceCount = source[i].maxInstanceCount;
				collections[i].smodelCollectionIndex = source[i].smodelCollectionIndex;
				collections[i].clutterLayerIndex = source[i].clutterLayerIndex;
				collections[i].clutterEntryIndex = source[i].clutterEntryIndex;
			}

			result.clutterCollectionCount = smodels.clutterCollectionCount;
			result.clutterCollections = reinterpret_cast<unsigned char*>(collections);
			result.unknown108 = copy_bytes<unsigned char>(smodels.clutterCollectionGPUData, smodels.clutterCollectionCount * sizeof(GfxClutterCollectionGPUData), allocator);
		}

		void convert_static_models(const GfxWorld* world, target::GfxWorldStaticModels& result, utils::memory::allocator& allocator)
		{
			const auto& smodels = world->smodels;

			result.surfaceCount = smodels.surfaceCount;
			result.modelCount = smodels.modelCount;
			result.collectionCount = smodels.collectionCount;
			result.instanceCount = smodels.instanceCount;
			result.unknown18Count = smodels.lmapTransformsCount;
			result.materialCount = smodels.materialCount;
			result.unknown20Size = (smodels.materialCount + 3) & ~3u;

			convert_clutter_collections(world, result, allocator);

			result.surfaces = copy_bytes<unsigned int>(smodels.surfaces, smodels.surfaceCount * sizeof(unsigned int), allocator);

			if (smodels.models && smodels.modelCount)
			{
				result.models = allocator.allocate_array<target::GfxWorldStaticModel>(smodels.modelCount);
				for (auto i = 0u; i < smodels.modelCount; i++)
				{
					if (const auto model = smodels.models[i].unknown0)
					{
						result.models[i].model = xmodel::reference(model, allocator);
					}

					result.models[i].flags = static_cast<unsigned char>(smodels.models[i].unknown8[0]);
					std::memcpy(result.models[i].unknown9, smodels.models[i].unknown8 + 1, sizeof(result.models[i].unknown9));
				}
			}

			result.collections = convert_static_model_collections(world, allocator);
			result.instanceFlags = copy_bytes<unsigned char>(smodels.instanceFlags, smodels.instanceCount, allocator); // TODO: JUP values 11, 13, 15 and 17 are not in stock T10
			result.collectionBounds = copy_bytes<unsigned char>(smodels.collectionBounds, smodels.collectionCount * sizeof(Bounds), allocator);

			if (smodels.materials && smodels.materialCount)
			{
				result.materials = allocator.allocate_array<target::Material*>(smodels.materialCount);
				for (auto i = 0u; i < smodels.materialCount; i++)
				{
					result.materials[i] = smodels.materials[i] ? name_reference<target::Material>(smodels.materials[i]->name.value, allocator) : nullptr;
				}
			}

			const auto mat_info = inspect_static_model_materials(smodels);
			std::vector<bool> decal_flags(smodels.materialCount, false);
			for (auto i = 0u; i < smodels.materialCount; i++)
			{
				decal_flags[i] = mat_info[i].decal;
			}

			result.modelStaticIndirection = convert_static_model_indirection(smodels, allocator);
			result.smodelInstanceData = copy_bytes<unsigned char>(smodels.smodelInstanceData, smodels.instanceCount * sizeof(GfxSModelInstanceData), allocator);
			result.unknownE8 = copy_bytes<unsigned char>(smodels.lmapTransforms, smodels.lmapTransformsCount * 0xA, allocator);
			result.smodelSurfData = copy_bytes<unsigned char>(smodels.smodelSurfData, smodels.surfaceCount * sizeof(GfxBaseSModelSurfData), allocator);
			result.smodelExpansionData = convert_static_model_expansion(smodels, allocator);
			result.smodelSurfMatIndirection = convert_static_model_surface_materials(smodels, mat_info, decal_flags, allocator);
			result.unknown148 = result.unknown20Size ? allocator.allocate_array<unsigned char>(result.unknown20Size) : nullptr;
			result.smodelSurfUGBIndirection = copy_bytes<unsigned int>(smodels.smodelSurfUGBIndirection, smodels.surfaceCount * sizeof(unsigned int), allocator);

			convert_splines(world, result, allocator);

			auto c0 = 0u;
			auto c1 = 0u;
			auto c2 = 0u;
			if (result.materials && smodels.materialCount && result.smodelSurfMatIndirection && smodels.surfaceCount)
			{
				std::vector<bool> has_surf(smodels.materialCount, false);
				std::vector<bool> all_1s_opaque(smodels.materialCount, true);
				std::vector<bool> has_2s_alpha_test(smodels.materialCount, false);
				for (auto i = 0u; i < smodels.surfaceCount; i++)
				{
					const auto& surf = result.smodelSurfMatIndirection[i];
					if (surf.smodelMaterialIndex >= smodels.materialCount)
					{
						continue;
					}

					const auto idx = surf.smodelMaterialIndex;
					has_surf[idx] = true;
					if (surf.cullType != target::SMODEL_SURF_CULL_OPAQUE || surf.unknown3 != 3)
					{
						all_1s_opaque[idx] = false;
					}

					if (surf.cullType == (target::SMODEL_SURF_CULL_OPAQUE & ~target::SMODEL_SURF_CULL_BACK_FACE) && surf.unknown3 == 1)
					{
						has_2s_alpha_test[idx] = true;
					}
				}

				std::array<std::vector<unsigned int>, 4> buckets;
				for (auto i = 0u; i < smodels.materialCount; i++)
				{
					if (has_surf[i] && all_1s_opaque[i])
					{
						buckets[decal_flags[i] ? 1 : 0].push_back(i);
					}
					else if (has_2s_alpha_test[i])
					{
						buckets[2].push_back(i);
					}
					else
					{
						buckets[3].push_back(i);
					}
				}

				std::vector<unsigned short> old_to_new(smodels.materialCount);
				const auto sorted_materials = allocator.allocate_array<target::Material*>(smodels.materialCount);
				auto out_idx = 0u;
				for (const auto& bucket : buckets)
				{
					for (const auto old_idx : bucket)
					{
						old_to_new[old_idx] = static_cast<unsigned short>(out_idx);
						sorted_materials[out_idx] = result.materials[old_idx];
						out_idx++;
					}
				}

				result.materials = sorted_materials;
				for (auto i = 0u; i < smodels.surfaceCount; i++)
				{
					auto& mat_idx = result.smodelSurfMatIndirection[i].smodelMaterialIndex;
					if (mat_idx < smodels.materialCount)
					{
						mat_idx = old_to_new[mat_idx];
					}
				}

				c0 = static_cast<unsigned int>(buckets[0].size());
				c1 = static_cast<unsigned int>(buckets[1].size());
				c2 = static_cast<unsigned int>(buckets[2].size());
			}

			auto& ranges = result.materialRanges;
			ranges[target::GFX_STATIC_MODEL_MATERIAL_RANGE_OPAQUE] = {0, c0};
			ranges[target::GFX_STATIC_MODEL_MATERIAL_RANGE_UNKNOWN_1] = {c0, c1};
			ranges[target::GFX_STATIC_MODEL_MATERIAL_RANGE_UNKNOWN_2] = {smodels.materialCount, 0};
			ranges[target::GFX_STATIC_MODEL_MATERIAL_RANGE_UNKNOWN_3] = {c0 + c1, c2};
			ranges[target::GFX_STATIC_MODEL_MATERIAL_RANGE_UNKNOWN_4] = {smodels.materialCount, 0};
		}

		void convert_decal_volumes(const GfxWorldUnknown2580& source, target::GfxWorldDecalVolumes& result, utils::memory::allocator& allocator)
		{
			result.materialCount = source.unknown0;
			result.maskCount = source.unknown4;
			result.unknown8Count = source.unknown8;

			if (source.unknown10 && source.unknown0)
			{
				result.materials = allocator.allocate_array<target::Material*>(source.unknown0);
				for (auto i = 0u; i < source.unknown0; i++)
				{
					result.materials[i] = source.unknown10[i] ? name_reference<target::Material>(source.unknown10[i]->name.value, allocator) : nullptr;
				}
			}

			if (source.unknown18 && source.unknown4)
			{
				result.masks = allocator.allocate_array<target::GfxDecalVolumeMask*>(source.unknown4);
				for (auto i = 0u; i < source.unknown4; i++)
				{
					result.masks[i] = source.unknown18[i] ? name_reference<target::GfxDecalVolumeMask>(source.unknown18[i]->name.value, allocator) : nullptr;
				}
			}

			result.unknown20 = copy_bytes<std::uint64_t>(source.unknown20, source.unknown8 * sizeof(std::uint64_t), allocator);
			result.unknown28 = source.unknown0 ? allocator.allocate_array<unsigned int>(source.unknown0) : nullptr;
			result.unknown30 = source.unknown4 ? allocator.allocate_array<unsigned int>(source.unknown4) : nullptr;
		}

		void convert_umbra_type3_entries(const GfxWorldUnknown4620& source, target::GfxWorldData& result, utils::memory::allocator& allocator)
		{
			std::memcpy(result.unknownAB28, source.unknown0, sizeof(result.unknownAB28));
			result.unknownAB30Count = source.unknown4;
			if (!source.unknown8 || !source.unknown4)
			{
				return;
			}

			result.unknownAB30 = allocator.allocate_array<target::GfxWorldUnknownAB30>(source.unknown4);
			for (auto i = 0u; i < source.unknown4; i++)
			{
				const auto& entry = source.unknown8[i];
				result.unknownAB30[i].count = entry.unknown0;
				result.unknownAB30[i].data = copy_bytes<unsigned int>(entry.unknown8, entry.unknown0 * sizeof(unsigned int), allocator);
			}
		}

		void convert_compressed_sun_shadow(const GfxWorldUnknown5690& source, target::GfxWorldUnknownAD90& result, utils::memory::allocator& allocator)
		{
			if (!source.unknown0 || !source.unknown10)
			{
				return;
			}

			result.unknown10Size = source.unknown0;
			result.unknown4Count = source.unknown4;
			result.unknown8Count = source.unknown8;
			result.unknownCCount = source.unknownC;
			result.unknown10 = copy_bytes<unsigned char>(source.unknown10, source.unknown0, allocator);
			result.unknown68 = copy_bytes<unsigned int>(source.unknown58, source.unknown4 * sizeof(unsigned int), allocator);
			result.unknown70 = copy_bytes<unsigned int>(source.unknown60, source.unknown8 * sizeof(unsigned int), allocator);
			result.unknown78 = copy_bytes<unsigned char>(source.unknown68, source.unknownC * 0xCull, allocator);

			const auto& from = source.info;
			auto& to = result.unknown18;
			std::memcpy(&to.bounds, &from.bounds, sizeof(to.bounds));
			to.unknown1C = from.texelSize;
			to.flags = (from.flags & (target::COMPRESSED_SUN_SHADOW_ENABLED | target::COMPRESSED_SUN_SHADOW_STREAMED))
				| target::COMPRESSED_SUN_SHADOW_UNKNOWN_8;
			std::memcpy(to.sunDirection, from.sunDirection, sizeof(to.sunDirection));
			to.resolution = from.resolution;
			to.tileCountPerSide = from.tileCountPerSide;
			to.texelSize = from.texelSize;
			std::memcpy(to.origin, from.origin, sizeof(to.origin));
			to.streamPoolSizeMb = from.streamPoolSizeMb;
			to.streamPoolOffsetMb = from.streamPoolOffsetMb;
		}

		void convert_static_shadow_casters(const GfxWorldUnknown13A0& source, target::GfxWorldUnknown6480& result, utils::memory::allocator& allocator)
		{
			result.unknown20Count = source.unknown0;
			result.unknown24Count = source.unknown4;
			result.unknown28Count = source.unknown8;
			result.unknown2CCount = source.unknown28;
			result.unknown0 = copy_bytes<unsigned short>(source.unknown10, source.unknown0 * sizeof(unsigned short), allocator);
			result.unknown10 = copy_bytes<unsigned int>(source.unknown18, source.unknown4 * sizeof(unsigned int), allocator);
			result.unknown18 = copy_bytes<unsigned char>(source.unknown20, source.unknown8 * 0x14, allocator);
			result.unknown30 = copy_bytes<unsigned int>(source.unknown30, source.unknown28 * sizeof(unsigned int), allocator);
			if (source.unknown0)
			{
				result.unknown8 = allocator.allocate_array<unsigned char>(source.unknown0);
				std::memset(result.unknown8, 7, source.unknown0); // stock value
			}
		}

		target::GfxWorld* convert(const GfxWorld* asset, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::GfxWorld>();
			result->name.value = asset->name.value;

			const auto data = allocator.allocate<target::GfxWorldData>();
			result->data = data;
			data->name.value = asset->name.value;
			data->baseName = allocator.duplicate_string(asset->baseName ? asset->baseName : "");
			std::memcpy(&data->unknown18, asset->unknown10 + 8, sizeof(data->unknown18));
			data->unknown1C = 0x243;
			data->lastSunPrimaryLightIndex = asset->lastSunPrimaryLightIndex;
			convert_primary_light_counts(asset->cells, data->primaryLightCounts);
			std::memcpy(&data->bounds, &asset->bounds, sizeof(data->bounds));
			std::memcpy(&data->unknown50, &asset->unknown3C, sizeof(data->unknown50));

			convert_dpvs_planes(asset->dpvsPlanes, data->dpvsPlanes, allocator);
			convert_surfaces(asset, data->surfaces, allocator);
			const auto* terrain = append_terrain(asset, *data, allocator);
			convert_static_models(asset, data->smodels, allocator);
			convert_decal_volumes(asset->unknown15E0, data->decalVolumes, allocator);
			convert_umbra_type3_entries(asset->unknown4620, *data, allocator);

			data->lightmapType = static_cast<target::GfxLightmapType>(asset->unknown438.lightmapType);
			data->lightmapCount = static_cast<int>(asset->unknown438.lightmapCount);
			data->lightmapEvBias = asset->unknown438.lightmapScale > 0.0f
				? static_cast<int>(std::lround(std::log2(asset->unknown438.lightmapScale)))
				: 0;
			data->lightmapTransientIndex = copy_array(asset->unknown438.lightmapTransientIndex, asset->unknown438.lightmapCount, allocator);

			convert_sky_illumination(asset->unknown640, data->images, allocator);

			convert_fallback_probes(asset, *data, allocator);

			convert_light_grid_zones(asset, *data, allocator);

			data->heightfieldCount = static_cast<int>(asset->heightfieldCount);
			data->heightfields = convert_heightfields(asset->heightfields, asset->heightfieldCount, allocator);
			data->unknown5BACCount = static_cast<int>(asset->unknown8B8);
			data->unknown5BB8 = convert_heightfields(asset->unknown8C0, asset->unknown8B8, allocator);

			convert_reflection_probes(asset->reflectionProbes, data->reflectionProbes, allocator);
			convert_dpvs_counts(asset->dpvs, *data);
			convert_umbra(asset->umbra, terrain, data->umbra, allocator);
			convert_static_shadow_casters(asset->unknown13A0, data->unknown6480, allocator);
			convert_compressed_sun_shadow(asset->unknown4710, data->unknownAD90, allocator);

			const auto world_name = xhash_name(asset->name);
			convert_shaders(asset->unknown1400, data->shaders, world_name, allocator);
			if (terrain)
			{
				terrain_surfaces::append_to_stream_tree(*terrain, data->shaders, allocator);
			}
			convert_model_resources(asset->unknown1468, data->unknown6560, world_name, allocator);
			convert_model_resources(asset->unknown14C8, data->unknown65C0, world_name, allocator);

			if (asset->unknown1528.unknown8)
			{
				data->unknown6628 = name_reference<target::Material>(asset->unknown1528.unknown8->name.value, allocator);
			}
			if (asset->unknown1528.unknown10)
			{
				data->unknown6630 = name_reference<target::GfxImage>(asset->unknown1528.unknown10->name.value, allocator);
			}
			if (asset->unknown1528.unknown18)
			{
				if (!data->unknown6630)
				{
					data->unknown6630 = name_reference<target::GfxImage>(dump_default_water_image(), allocator);
				}
				data->unknown6620[0] = 1;
				data->unknown6620[1] = 1;
				data->unknown6620[2] = 1;
				data->waterSystem = name_reference<target::WaterSystem>(asset->unknown1528.unknown18->name.value, allocator);
			}

			data->weather.volumeCount = 1;
			data->weather.volumes = allocator.allocate_array<target::GfxWorldWeatherVolume>(1);
			data->weather.volumes[0].defaultWeather = 0xFFF;
			data->weather.volumes[0].volumetricCloud = volumetriccloud::map_reference(allocator);
			if (asset->volumetricHeightmap)
			{
				data->weather.volumes[0].volumetricHeightmap =
					name_reference<target::VolumetricHeightmap>(asset->volumetricHeightmap->name.value, allocator);
				for (auto axis = 0; axis < 3; ++axis)
				{
					const auto mins = asset->volumetricHeightmapMins[axis];
					data->volumetricHeightmapMins[axis] = mins;
					data->volumetricHeightmapMaxs[axis] = mins + std::max(1.0f, asset->volumetricHeightmapMaxs[axis] - mins); // 0x7FF747D4C486
				}
			}
			data->volumeLighting = allocator.allocate_array<target::GfxWorldWeatherVolumeLighting*>(1);
			data->volumeLighting[0] = clone_volume_lighting(asset, allocator);

			data->transientZoneCount = asset->transientZoneCount;
			for (auto i = 0u; i < asset->transientZoneCount && i < std::size(asset->transientZones); i++)
			{
				if (asset->transientZones[i])
				{
					data->transientZones[i] = name_reference<target::GfxWorldTransientZone>(asset->transientZones[i]->name.value, allocator);
				}
			}

			return result;
		}

		unsigned int convert_decal_rotation(const unsigned int packed)
		{
			const auto third = (packed >> 20) & 0x1FF;
			return (packed & 0xC00FFFFF) | (std::min((third * 511 + 127) / 255, 0x3FFu) << 20);
		}

		target::GfxTransientDecalVolumes* convert_transient_decal_volumes(const GfxTransientDecalVolumes* source, utils::memory::allocator& allocator)
		{
			if (!source)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::GfxTransientDecalVolumes>();
			result->decalVolumeCount = source->decalVolumeCount;
			result->firstCollection = source->firstCollection;
			result->collectionCount = source->collectionCount;
			std::memcpy(result->unknown8, source->unknown8, sizeof(result->unknown8));
			result->unknown28Count = source->unknown28Count;
			result->unknown30Count = source->unknown30Count;
			result->unknown28 = copy_array(source->unknown28, source->unknown28Count, allocator);
			result->unknown30 = copy_array(source->unknown30, source->unknown30Count, allocator);
			std::memcpy(result->unknown48, source->unknown48, sizeof(result->unknown48));

			if (source->decalVolumes && source->decalVolumeCount)
			{
				const auto volumes = reinterpret_cast<const GfxDecalVolume*>(source->decalVolumes);
				const auto converted = allocator.allocate_array<target::GfxDecalVolume>(source->decalVolumeCount);
				for (auto i = 0u; i < source->decalVolumeCount; i++)
				{
					std::memcpy(converted[i].origin, volumes[i].origin, sizeof(converted[i].origin));
					converted[i].packedRotation = convert_decal_rotation(volumes[i].packedRotation);
					converted[i].packedHalfSize = volumes[i].packedHalfSize;
					converted[i].unknown14 = volumes[i].unknown14;
					converted[i].unknown18[0] = 0x3C00; // half 1.0
					converted[i].unknown18[3] = 0x3C00;
					std::memcpy(converted[i].uvTransform, volumes[i].uvTransform, sizeof(converted[i].uvTransform));
					std::memcpy(converted[i].unknown30, volumes[i].unknown24, sizeof(converted[i].unknown30));
				}
				result->decalVolumes = reinterpret_cast<char*>(converted);
			}

			result->unknown40 = copy_array(source->unknown40, source->decalVolumeCount, allocator);
			result->collectionBounds = copy_bytes<target::Bounds>(source->collectionBounds, source->collectionCount * sizeof(Bounds), allocator);
			result->unknown58 = copy_bytes<char>(source->unknown58, source->decalVolumeCount * 0x10, allocator);
			return result;
		}

		target::GfxTransientUnknownC8* convert_transient_unknown_c8(const GfxTransientUnknown98* source, utils::memory::allocator& allocator)
		{
			if (!source)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::GfxTransientUnknownC8>();
			result->count = source->count;
			if (!source->entries || !source->count)
			{
				return result;
			}

			result->entries = allocator.allocate_array<char>(source->count * 0xA0);
			for (auto i = 0u; i < source->count; i++)
			{
				std::memcpy(result->entries + i * 0xA0, source->entries + i * 0x98, 0x98);
			}

			return result;
		}

		target::GfxLightmapAtlasDataTemp* convert_lightmaps(const GfxLightmapAtlasDataTemp* source, const std::string& zone_name, utils::memory::allocator& allocator)
		{
			if (!source)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::GfxLightmapAtlasDataTemp>();
			result->transientZone = source->transientZone;
			result->numLightmaps = source->numLightmaps;
			result->firstLightmapIndex = source->firstLightmapIndex;
			result->lightmapType = static_cast<target::GfxLightmapType>(source->lightmapType);
			for (auto i = 0u; i < std::size(source->lightmaps); i++)
			{
				for (auto j = 0u; j < std::size(source->lightmaps[i].textures); j++)
				{
					const auto& texture = source->lightmaps[i].textures[j];
					auto& converted = result->lightmaps[i].textures[j];
					std::memcpy(&converted.desc, &texture.desc, sizeof(converted.desc));
					std::memcpy(&converted.textureId, &texture.textureId, sizeof(converted.textureId));

					const auto format = gfximage::convert_format(static_cast<unsigned char>(texture.desc.format));
					if (!format)
					{
						ZONETOOL_WARNING("gfxworldtransientzone \"%s\": lightmap %u texture %u pixel format %u has no T10 format", zone_name.data(), i, j, static_cast<unsigned int>(texture.desc.format));
						continue;
					}

					converted.desc.format = *format;
					converted.pixels = copy_array(texture.pixels, texture.desc.totalSize, allocator);
				}
			}

			return result;
		}

		std::string read_buffer(const CompressedBuffer& buffer)
		{
			if (buffer.data)
			{
				return {buffer.data, buffer.size};
			}

			const auto key = stream_key(buffer.size, buffer.flags);
			return key ? zonetool::jup::xpak::read(key).value_or(std::string{}) : std::string{};
		}

		target::GfxLightGridChunk* convert_light_grid_chunk(const GfxLightGridChunk* source, const unsigned int zone_index, const std::string& zone_name, utils::memory::allocator& allocator)
		{
			if (!source || !source->buffer.blocks || !source->probeData)
			{
				return nullptr;
			}

			const auto source_data = read_buffer(source->buffer);

			const auto source_page_count = source->buffer.blockInfo >> 7;
			if (source_page_count < 9)
			{
				ZONETOOL_WARNING("gfxworldtransientzone \"%s\": neural light grid chunk has %u pages (expected 9)", zone_name.data(), source_page_count);
				return nullptr;
			}

			const auto* src_pages = reinterpret_cast<const target::GfxDataBlobPage*>(source->buffer.blocks);
			if (src_pages[0].stride != sizeof(target::GfxLightGridTopLevelNode) || src_pages[0].count != source->dim[0] * source->dim[1]
				|| src_pages[1].stride != sizeof(unsigned int) || src_pages[1].count != source->topCount
				|| src_pages[7].stride != 4 || src_pages[7].count != source->probeCount)
			{
				ZONETOOL_WARNING("gfxworldtransientzone \"%s\": unexpected neural light grid page layout", zone_name.data());
				return nullptr;
			}

			for (auto i = 0u; i < 9; i++)
			{
				if (static_cast<std::size_t>(src_pages[i].offset) + static_cast<std::size_t>(src_pages[i].stride) * src_pages[i].count > source_data.size())
				{
					ZONETOOL_WARNING("gfxworldtransientzone \"%s\": light grid page %u is outside of the data (%zu bytes)", zone_name.data(), i, source_data.size());
					return nullptr;
				}
			}

			const auto result = allocator.allocate<target::GfxLightGridChunk>();
			std::memcpy(result->min, source->min, sizeof(result->min));
			std::memcpy(result->max, source->max, sizeof(result->max));
			std::memcpy(result->dim, source->dim, sizeof(result->dim));
			result->cellSize = source->dim[0]
				? (source->max[0] - source->min[0]) / static_cast<float>(source->dim[0])
				: 2048.0f;
			result->topCount = source->topCount;
			result->internalCount = source->internalCount;
			result->leafCount = source->leafCount;
			result->probeCount = source->probeCount;
			result->brickCount = source->brickCount;
			result->unknown70[0] = zone_index;

			constexpr std::array<unsigned int, 8> page_types = {
				0x1000800u, 0x1000800u, 0x1000800u, 0x1000800u,
				0x1000800u, 0x802u, 0x1400u, 0x1201u,
			};
			const std::array<unsigned int, 8> strides = {
				16u, 4u,
				src_pages[2].stride, src_pages[3].stride, src_pages[4].stride,
				src_pages[5].stride, src_pages[6].stride, src_pages[8].stride,
			};
			const std::array<unsigned int, 8> counts = {
				src_pages[0].count, source->topCount,
				src_pages[2].count, src_pages[3].count, src_pages[4].count,
				src_pages[5].count, src_pages[6].count, src_pages[8].count,
			};

			const auto pages = allocator.allocate_array<target::GfxDataBlobPage>(8);
			auto offset = 0u;
			for (auto i = 0u; i < 8; i++)
			{
				offset = (offset + 15u) & ~15u;
				pages[i].type = page_types[i];
				pages[i].offset = offset;
				pages[i].stride = strides[i];
				pages[i].count = counts[i];
				offset += strides[i] * counts[i];
			}

			const auto total_size = (offset + 31u) & ~31u;
			const auto blob_data = allocator.allocate_array<unsigned char>(total_size);

			const auto* source_nodes = reinterpret_cast<const target::GfxLightGridTopLevelNode*>(source_data.data() + src_pages[0].offset);
			const auto* source_roots = reinterpret_cast<const unsigned int*>(source_data.data() + src_pages[1].offset);
			auto* nodes = reinterpret_cast<target::GfxLightGridTopLevelNode*>(blob_data + pages[0].offset);
			auto* roots = reinterpret_cast<unsigned int*>(blob_data + pages[1].offset);
			auto root_count = 0u;
			for (auto i = 0u; i < src_pages[0].count; i++)
			{
				nodes[i] = source_nodes[i];
				nodes[i].firstRoot = root_count;
				for (auto z = source_nodes[i].minLayer; z <= source_nodes[i].maxLayer; z++)
				{
					const auto source_root = source_nodes[i].firstRoot + (z - source_nodes[i].minLayer);
					if (source_root >= source->topCount || root_count >= source->topCount)
					{
						ZONETOOL_WARNING("gfxworldtransientzone \"%s\": the light grid top level nodes do not match the root count", zone_name.data());
						return nullptr;
					}

					roots[root_count++] = source_roots[source_root];
				}
			}

			const std::array<unsigned int, 6> copy_src = {2u, 3u, 4u, 5u, 6u, 8u};
			for (auto idx = 0u; idx < copy_src.size(); idx++)
			{
				const auto dst_idx = idx + 2u;
				const auto src_idx = copy_src[idx];
				const auto byte_count = static_cast<std::size_t>(strides[dst_idx]) * counts[dst_idx];
				if (byte_count)
				{
					std::memcpy(blob_data + pages[dst_idx].offset, source_data.data() + src_pages[src_idx].offset, byte_count);
				}
			}

			result->blob.size = total_size;
			result->blob.flags = target::DATA_BLOB_RESIDENT;
			result->blob.bufferPages = pages;
			result->blob.data = blob_data;
			result->blob.layout = static_cast<target::DataBlobLayout>((8u << 9) | 9u);

			result->blobCount = 1;
			result->blobs = allocator.allocate_array<target::DataBlob>(1);

			const auto sub_page = allocator.allocate<target::GfxDataBlobPage>();
			sub_page->type = 0x802u;
			sub_page->offset = 0;
			sub_page->stride = 32u;
			sub_page->count = source->probeCount;

			const auto sub_size = (source->probeCount * 32u + 31u) & ~31u;
			const auto sub_data = allocator.allocate_array<unsigned char>(sub_size);
			const auto* src_bricks = reinterpret_cast<const std::uint32_t*>(source_data.data() + src_pages[7].offset);
			for (auto k = 0u; k < source->probeCount; k++)
			{
				std::memcpy(sub_data + k * 32, source->probeData + k * 32, 28);
				std::memcpy(sub_data + k * 32 + 28, &src_bricks[k], sizeof(std::uint32_t));
			}

			result->blobs[0].size = sub_size;
			result->blobs[0].flags = target::DATA_BLOB_RESIDENT;
			result->blobs[0].bufferPages = sub_page;
			result->blobs[0].data = sub_data;
			result->blobs[0].layout = static_cast<target::DataBlobLayout>((1u << 9) | 9u);

			return result;
		}

		void convert_light_grid(const GfxTransientLightGrid& source, target::GfxTransientLightGrid& result, const unsigned int zone_index, const std::string& zone_name, utils::memory::allocator& allocator)
		{
			if (source.chunks && source.chunks->chunkCount && source.chunks->chunks)
			{
				const auto list = allocator.allocate<target::GfxLightGridChunkList>();
				std::memcpy(list, source.chunks->unknown0, sizeof(source.chunks->unknown0));
				list->chunks = allocator.allocate_array<target::GfxLightGridChunk*>(source.chunks->chunkCount);
				for (auto i = 0u; i < source.chunks->chunkCount; i++)
				{
					if (auto* chunk = convert_light_grid_chunk(source.chunks->chunks[i], zone_index, zone_name, allocator))
					{
						list->chunks[list->chunkCount++] = chunk;
					}
				}

				if (list->chunkCount != source.chunks->chunkCount)
				{
					ZONETOOL_WARNING("gfxworldtransientzone \"%s\": %u of %u light grid chunks have no data", zone_name.data(),
						source.chunks->chunkCount - list->chunkCount, source.chunks->chunkCount);
				}

				result.chunks = list->chunkCount ? list : nullptr;
			}
			else
			{
				result.chunks = lightgrid::convert_volume(source.volume, zone_name, allocator);
			}

			if (source.unknown18 && source.unknown18Count)
			{
				result.unknown10Count = source.unknown18Count;
				result.unknown10 = copy_bytes<char>(source.unknown18, source.unknown18Count * sizeof(GfxStaticModelLightGridVolume), allocator);
			}

			if (source.atlas)
			{
				const auto atlas = allocator.allocate<target::GfxLightGridAtlas>();
				atlas->widthAndHeight = source.atlas->widthAndHeight;
				atlas->depth = source.atlas->depth;
				atlas->entryCount = source.atlas->entryCount;
				atlas->worldTransient = source.atlas->worldTransient;
				atlas->unknownE = source.atlas->unknownE;

				for (auto i = 0u; i < std::size(source.atlas->images); i++)
				{
					const auto& src_img = source.atlas->images[i];
					auto& dst_img = atlas->images[i];
					std::memcpy(&dst_img.desc, &src_img.desc, sizeof(dst_img.desc));
					std::memcpy(&dst_img.textureId, &src_img.textureId, sizeof(dst_img.textureId));

					const auto format = gfximage::convert_format(static_cast<unsigned char>(src_img.desc.format));
					if (!format)
					{
						ZONETOOL_WARNING("gfxworldtransientzone \"%s\": light grid atlas image %u pixel format %u has no T10 format",
							zone_name.data(), i, static_cast<unsigned int>(src_img.desc.format));
						continue;
					}

					dst_img.desc.format = *format;
					dst_img.pixels = copy_array(src_img.pixels, src_img.desc.totalSize, allocator);
				}

				if (source.atlas->entryCount && source.atlas->unknown60 && source.unknown18 && source.unknown18Count >= source.atlas->entryCount)
				{
					const auto* entries = reinterpret_cast<const GfxLightGridAtlasEntry*>(source.atlas->unknown60);
					const auto* volumes = reinterpret_cast<const GfxStaticModelLightGridVolume*>(source.unknown18);
					atlas->unknown68 = allocator.allocate_array<std::uint64_t>(source.atlas->entryCount);
					const auto transforms = allocator.allocate_array<target::GfxLightGridAtlasTransform>(source.atlas->entryCount);

					const auto wh = static_cast<float>(atlas->widthAndHeight);
					const auto depth = static_cast<float>(atlas->depth);
					for (auto i = 0u; i < source.atlas->entryCount; i++)
					{
						const auto x = static_cast<unsigned int>(std::max(0l, std::lround(entries[i].uvBias[0] * wh - 0.5f)));
						const auto y = static_cast<unsigned int>(std::max(0l, std::lround(entries[i].uvBias[1] * wh - 0.5f)));
						const auto z = static_cast<unsigned int>(std::max(0l, std::lround(entries[i].uvBias[2] * depth - 0.5f)));
						const auto sx = volumes[i].m_volumeSize[0] ? volumes[i].m_volumeSize[0] - 1u : 0u;
						const auto sy = volumes[i].m_volumeSize[1] ? volumes[i].m_volumeSize[1] - 1u : 0u;
						const auto sz = volumes[i].m_volumeSize[2] ? volumes[i].m_volumeSize[2] - 1u : 0u;
						const auto lo = (x & 0x3Fu) | ((y & 0x3Fu) << 6) | ((z & 0x3Fu) << 12);
						const auto hi = (sx & 0x3Fu) | ((sy & 0x3Fu) << 6) | ((sz & 0x3Fu) << 12);
						atlas->unknown68[i] = static_cast<std::uint64_t>(lo) | (static_cast<std::uint64_t>(hi) << 32);

						convert_volume_transform(volumes[i].volumeTransform, transforms[i]);
						std::memcpy(&transforms[i].flags, volumes[i].flags, sizeof(transforms[i].flags));
					}

					atlas->unknown70 = reinterpret_cast<char*>(transforms);
				}

				result.atlas = atlas;
			}
		}

		target::GfxTransientUnknownD0* convert_transient_unknown_d0(const GfxTransientUnknownA0* source, utils::memory::allocator& allocator)
		{
			if (!source)
			{
				return nullptr;
			}

			const auto result = allocator.allocate<target::GfxTransientUnknownD0>();
			result->unknown0 = 0xFFFF0000u;
			result->entryCount = 1;
			result->entries = allocator.allocate_array<target::GfxTransientUnknownD0Entry>(1);

			auto& dst = result->entries[0];
			std::memcpy(dst.unknown0, source->unknown0, sizeof(dst.unknown0));
			std::memcpy(dst.unknown20Size, source->unknown20Size, sizeof(dst.unknown20Size));
			std::memcpy(dst.unknown28Size, source->unknown28Size, sizeof(dst.unknown28Size));
			std::memcpy(dst.unknown1C, source->unknown1C, sizeof(dst.unknown1C));
			const auto count20 = static_cast<std::size_t>(source->unknown20Size[0]) * source->unknown20Size[1] * source->unknown20Size[2];
			const auto count28 = 3ull * source->unknown28Size[0] * source->unknown28Size[1] * source->unknown28Size[2];
			dst.unknown20 = copy_array(source->unknown20, count20, allocator);
			dst.unknown28 = copy_array(source->unknown28, count28, allocator);
			dst.image = source->image ? name_reference<target::GfxImage>(source->image->name.value, allocator) : nullptr;
			std::memcpy(dst.unknown38, source->unknown38, sizeof(dst.unknown38));
			return result;
		}

		void convert_transient_unknown_e8(const GfxTransientUnknownE8& source, target::GfxWorldTransientZone& result, utils::memory::allocator& allocator)
		{
			std::memcpy(result.unknown118, source.unknown0, sizeof(result.unknown118));
			result.unknown130Count = source.unknown18Count;
			result.unknown130 = copy_array(source.unknown18, source.unknown18Count * 0x34ull, allocator);
			result.unknown138Count = source.unknown20Count;
			result.unknown138 = copy_bytes<std::uint64_t>(source.unknown20, source.unknown20Count * sizeof(std::uint64_t), allocator);
			std::memcpy(result.unknown140Count, source.unknown28Count, sizeof(result.unknown140Count));
			result.unknown140 = copy_array(source.unknown28, (static_cast<std::size_t>(source.unknown28Count[0]) + source.unknown28Count[1]) * 0x18, allocator);
			std::memcpy(result.unknown158, source.unknown40, sizeof(result.unknown158));
		}

		void convert_transient_unknown_138(const GfxTransientUnknown138& source, target::GfxTransientUnknown168& result, utils::memory::allocator& allocator)
		{
			result.unknown0Count = source.unknown0Count;
			result.unknown0 = copy_array(source.unknown0, source.unknown0Count, allocator);
			result.unknown8Count = source.unknown8Count;
			result.unknown8 = copy_array(source.unknown8, source.unknown8Count, allocator);
			result.unknown10Count = source.unknown10Count;
			result.unknown18 = copy_array(source.unknown18, source.unknown10Count, allocator);
			std::memcpy(result.unknown2C, source.unknown2C, sizeof(result.unknown2C));
			if (source.unknown10 && source.unknown10Count)
			{
				const auto points = reinterpret_cast<const vec3_t*>(source.unknown10);
				const auto bounds = allocator.allocate_array<target::Bounds>(source.unknown10Count);
				for (auto i = 0u; i < source.unknown10Count; i++)
				{
					std::memcpy(bounds[i].midPoint, points[i], sizeof(bounds[i].midPoint));
				}
				result.unknown10 = reinterpret_cast<char*>(bounds);
			}
		}

		void append_terrain(const terrain_surfaces::world_terrain& terrain, std::string& data)
		{
			target::GfxUmbraTomeData header{};
			if (data.size() < sizeof(header))
			{
				throw std::runtime_error("an umbra tome is not on disk");
			}

			std::memcpy(&header, data.data(), sizeof(header));
			data.replace(sizeof(header), header.tomeSize, terrain_surfaces::append_to_tome(terrain, data.substr(sizeof(header), header.tomeSize)));
			header.tomeSize = data.size() - sizeof(header);
			std::memcpy(data.data(), &header, sizeof(header));
		}

		target::GfxLightGridChunkList merge_light_grids(const GfxWorld* world, const unsigned int first_zone, utils::memory::allocator& allocator)
		{
			std::vector<unsigned int> zones = {first_zone};
			for (auto i = 0u; i < world->transientZoneCount; i++)
			{
				if (i != first_zone && world->transientZones[i])
				{
					zones.push_back(i);
				}
			}

			std::vector<target::GfxLightGridChunk*> chunks;
			for (const auto index : zones)
			{
				const auto zone_name = xhash_name(world->transientZones[index]->name);
				const auto* zone = static_cast<const GfxWorldTransientZone*>(db_find_asset(ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE, zone_name));
				target::GfxTransientLightGrid grid{};
				if (zone && (index == first_zone || zone->lightGrid.chunks))
				{
					convert_light_grid(zone->lightGrid, grid, index, zone_name, allocator);
				}

				if (grid.chunks)
				{
					chunks.append_range(std::span(grid.chunks->chunks, grid.chunks->chunkCount));
				}
			}

			target::GfxLightGridChunkList result{};
			result.chunkCount = static_cast<unsigned int>(chunks.size());
			result.chunks = copy_array(chunks.data(), chunks.size(), allocator);
			return result;
		}

		target::GfxWorldTransientZone* convert(const GfxWorldTransientZone* asset, utils::memory::allocator& allocator)
		{
			const auto result = allocator.allocate<target::GfxWorldTransientZone>();
			result->name.value = asset->name.value;
			result->unknown8 = allocator.allocate_array<char>(0x10);

			const auto world = find_world();
			const auto zone_index = world ? find_zone_index(world, asset) : std::nullopt;
			const auto packed = zone_index ? pack_draw_verts(world, *zone_index, asset) : std::nullopt;
			if (!packed)
			{
				ZONETOOL_ERROR("gfxworldtransientzone \"%s\": cannot repack the draw vertices", xhash_name(asset->name).data());
				return nullptr;
			}

			std::memcpy(&result->worldKey, world->unknown10 + 8, sizeof(result->worldKey));
			result->zoneOffset = *zone_index;

			const auto& source = asset->drawVerts;
			auto& verts = result->drawVerts;
			verts.unknownC = *zone_index;
			verts.posDataSize = source.posDataSize;
			verts.posData = copy_array(source.posData, (source.posDataSize + 3) & ~3u, allocator);
			verts.indexCount = source.indexCount;
			verts.indices = copy_array(source.indices, (source.indexCount + 1) & ~1u, allocator);
			verts.unknown28Count = static_cast<unsigned int>(packed->clusters.size());
			verts.unknown28 = copy_bytes<char>(packed->clusters.data(), packed->clusters.size() * sizeof(target::XSurfaceTriCluster), allocator);
			verts.unknown30Size = static_cast<unsigned int>(packed->stream.size());
			verts.unknown30 = copy_bytes<char>(packed->stream.data(), packed->stream.size(), allocator);

			const auto zone_name = xhash_name(asset->name);
			result->tempLightmapData = convert_lightmaps(asset->tempLightmapData, zone_name, allocator);
			convert_light_grid(asset->lightGrid, result->lightGrid, *zone_index, zone_name, allocator);
			result->decalVolumes = convert_transient_decal_volumes(asset->decalVolumes, allocator);
			result->unknownC8 = convert_transient_unknown_c8(asset->unknown98, allocator);
			result->unknownD0 = convert_transient_unknown_d0(asset->unknownA0, allocator);

			if (asset->umbraTomes && asset->umbraTomeCount)
			{
				result->umbraTomeCount = asset->umbraTomeCount;
				result->umbraTomes = allocator.allocate_array<target::GfxUmbraTome*>(asset->umbraTomeCount);
				for (auto i = 0u; i < asset->umbraTomeCount; i++)
				{
					result->umbraTomes[i] = asset->umbraTomes[i] ? name_reference<target::GfxUmbraTome>(asset->umbraTomes[i]->name.value, allocator) : nullptr;
				}
			}

			std::memcpy(result->unknownDC, asset->unknownC0, sizeof(result->unknownDC));
			convert_transient_unknown_e8(asset->unknownF8, *result, allocator);
			convert_transient_unknown_138(asset->unknown148, result->unknown168, allocator);

			const GfxImage* images[] = {asset->image, asset->unknownF0};
			for (auto i = 0u; i < std::size(images); i++)
			{
				result->images[i] = images[i] ? name_reference<target::GfxImage>(images[i]->name.value, allocator) : nullptr;
			}

			if (asset->reflectionProbes)
			{
				result->reflectionProbes = convert_transient_reflection_probes(*asset->reflectionProbes, zone_name, allocator);
			}
			else if (*zone_index == 0)
			{
				result->reflectionProbes = convert_transient_reflection_probes(world->reflectionProbes, allocator);
			}

			if (const auto* terrain = terrain_surfaces::find())
			{
				terrain_surfaces::scale_lightmap_coords(*terrain, *zone_index, verts.posData, verts.posDataSize);
				if (terrain->zone == *zone_index)
				{
					terrain_surfaces::append_to_zone(*terrain, merge_light_grids(world, *zone_index, allocator), *result, allocator);
				}
			}

			return result;
		}
	}

	void dump(GfxWorld* asset)
	{
		utils::memory::allocator allocator;
		const auto converted = convert(asset, allocator);
		target::gfx_world::dump(converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_GFXWORLD), target::get_asset_name(target::ASSET_TYPE_GFXWORLD, converted));
		dump_vision_set(asset);
	}

	void dump(GfxWorldTransientZone* asset)
	{
		utils::memory::allocator allocator;
		const auto converted = convert(asset, allocator);
		if (!converted)
		{
			return;
		}

		target::gfx_world_transient_zone::dump(converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE),
			target::get_asset_name(target::ASSET_TYPE_GFXWORLD_TRANSIENT_ZONE, converted));
	}

	void dump(GfxUmbraTome* asset)
	{
		target::GfxUmbraTome converted{};
		converted.name.value = asset->name.value;
		converted.data.data = asset->data.data;
		converted.data.size = asset->data.size;
		converted.data.flags = asset->data.flags;

		const auto name = target::get_asset_name(target::ASSET_TYPE_GFXUMBRATOME, &converted);
		const auto is_resident = (asset->data.flags & 0x80000000u) != 0;
		const auto key = is_resident ? 0 : stream_key(asset->data.size, asset->data.flags);
		const auto* terrain = terrain_surfaces::find();
		std::string tome;
		if (terrain && is_resident)
		{
			tome.assign(reinterpret_cast<const char*>(asset->data.data), asset->data.size);
			append_terrain(*terrain, tome);
			converted.data.data = reinterpret_cast<decltype(converted.data.data)>(tome.data());
			converted.data.size = static_cast<unsigned int>(tome.size());
		}
		else if (terrain && key)
		{
			tome = zonetool::jup::xpak::read(key).value_or("");
			append_terrain(*terrain, tome);
			const auto new_key = terrain_data::write_stream(tome);
			converted.data.size = static_cast<unsigned int>(new_key);
			converted.data.flags = static_cast<decltype(converted.data.flags)>(new_key >> 32);
		}
		else if (key)
		{
			dump_stream(key, std::format("gfxumbratome \"{}\"", name));
		}

		target::gfx_umbra_tome::dump(&converted);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_GFXUMBRATOME), name);
	}
}
