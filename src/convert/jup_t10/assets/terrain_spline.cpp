#include <std_include.hpp>

#include "../include.hpp"
#include "terrain_spline.hpp"

#include <DirectXMath.h>

namespace zonetool::jup::converter::t10::terrain_spline
{
	using terrain_decals::corner;
	using terrain_surfaces::cross;
	using terrain_surfaces::dot;
	using terrain_surfaces::normalize;
	using terrain_surfaces::vec3;

	namespace
	{
		using quaternion = std::array<float, 4>;

		struct curve_frame
		{
			vec3 position;
			vec3 right;
			vec3 up;
			quaternion rotation;
		};

		float unpack(const GfxSplinePaletteRange& range, const unsigned int value, const unsigned int bits)
		{
			return range.minimum + static_cast<float>(value) / static_cast<float>((1u << bits) - 1) * range.scale;
		}

		float unpack_length(const float scale, const unsigned int value)
		{
			return static_cast<float>(value) / 0xFFFFF * scale;
		}

		quaternion make_quaternion(const unsigned int largest, const vec3& parts)
		{
			quaternion result{};
			for (auto i = 0u, part = 0u; i < result.size(); i++)
			{
				result[i] = i == largest ? std::sqrt(std::max(0.0f, 1.0f - dot(parts, parts))) : parts[part++];
			}
			return result;
		}

		float unpack_rotation(const unsigned int value, const unsigned int bits)
		{
			return (static_cast<float>(value) / static_cast<float>((1u << bits) - 1) * 2.0f - 1.0f) / std::numbers::sqrt2_v<float>;
		}

		vec3 rotate(const quaternion& rotation, const vec3& value, const bool is_inverse)
		{
			const auto sign = is_inverse ? -1.0f : 1.0f;
			const vec3 axis = {rotation[0] * sign, rotation[1] * sign, rotation[2] * sign};
			const auto first = cross(axis, value);
			const auto second = cross(axis, first);
			vec3 result{};
			for (auto i = 0u; i < 3; i++)
			{
				result[i] = value[i] + 2.0f * (rotation[3] * first[i] + second[i]);
			}
			return result;
		}

		vec3 get_up(const GfxSplineDecal& decal, const GfxSplineDecalPalettes& palettes, const GfxSplineCurve& curve, const float fraction)
		{
			if (decal.hasRotation)
			{
				std::array<float, 3> sine{}, cosine{};
				for (auto i = 0u; i < 3; i++)
				{
					const auto angle = DirectX::XMConvertToRadians(palettes.rotations[decal.rotation][i]);
					sine[i] = std::sin(angle);
					cosine[i] = std::cos(angle);
				}
				return {sine[0] * cosine[1] * cosine[2] + sine[2] * sine[1], sine[0] * sine[1] * cosine[2] - sine[2] * cosine[1], cosine[2] * cosine[0]};
			}

			std::array<quaternion, 2> ends{};
			for (auto i = 0u; i < ends.size(); i++)
			{
				const auto& up = curve.up[i];
				ends[i] = make_quaternion(up.largest, {unpack_rotation(up.a, 10), unpack_rotation(up.b, 10), unpack_rotation(up.c, 10)});
			}

			const auto sign = std::inner_product(ends[0].begin(), ends[0].end(), ends[1].begin(), 0.0f) < 0.0f ? -1.0f : 1.0f;
			quaternion rotation{};
			std::ranges::transform(ends[0], ends[1], rotation.begin(), [&](const float first, const float second) { return std::lerp(first, second * sign, fraction); });
			const auto length = std::sqrt(std::inner_product(rotation.begin(), rotation.end(), rotation.begin(), 0.0f));
			std::ranges::transform(rotation, rotation.begin(), [&](const float value) { return value / length; });
			return rotate(rotation, {0.0f, 0.0f, 1.0f}, false);
		}

		vec3 unpack_vector(const GfxSplinePaletteRange (&ranges)[3], const std::array<unsigned int, 3>& values, const std::array<unsigned int, 3>& bits)
		{
			return {unpack(ranges[0], values[0], bits[0]), unpack(ranges[1], values[1], bits[1]), unpack(ranges[2], values[2], bits[2])};
		}

		curve_frame get_frame(const GfxSplineDecal& decal, const GfxSplineDecalPalettes& palettes, const GfxSplineCurve& curve, const float fraction)
		{
			const auto inside = std::min(fraction, 1.0f);
			const auto forward_constant = unpack_vector(palettes.forwardConstant, {curve.forwardConstantX, curve.forwardConstantY, curve.forwardConstantZ}, {20, 20, 18});
			const auto forward_linear = unpack_vector(palettes.forwardLinear, {curve.forwardLinearX, curve.forwardLinearY, curve.forwardLinearZ}, {16, 16, 16});
			const auto forward_quadratic = unpack_vector(palettes.forwardQuadratic, {curve.forwardQuadraticX, curve.forwardQuadraticY, curve.forwardQuadraticZ}, {16, 16, 16});
			const auto origin = unpack_vector(palettes.origin, {curve.originX, curve.originY, curve.originZ}, {6, 5, 5});
			const auto linear = unpack_vector(palettes.linear, {curve.linearX, curve.linearY, curve.linearZ}, {19, 16, 16});
			const auto quadratic = unpack_vector(palettes.quadratic, {curve.quadraticX, curve.quadraticY, curve.quadraticZ}, {16, 16, 16});
			const auto cubic = unpack_vector(palettes.cubic, {curve.cubicX, curve.cubicY, curve.cubicZ}, {16, 16, 16});

			vec3 forward{};
			for (auto i = 0u; i < 3; i++)
			{
				forward[i] = forward_constant[i] + inside * (forward_linear[i] + inside * forward_quadratic[i]);
			}
			forward = normalize(forward);

			auto right = cross(get_up(decal, palettes, curve, fraction), forward);
			if (std::sqrt(dot(right, right)) <= 0.01f)
			{
				right = cross(std::abs(forward[2]) == 1.0f ? vec3{0.0f, 1.0f, 0.0f} : vec3{0.0f, 0.0f, 1.0f}, forward);
			}
			right = normalize(right);

			const auto rotation = make_quaternion(curve.rotationLargest, {unpack_rotation(curve.rotationA, 15), unpack_rotation(curve.rotationB, 15),
				unpack_rotation(curve.rotationC, 16)});
			const auto up = rotate(rotation, cross(forward, right), false);
			right = rotate(rotation, right, false);
			forward = rotate(rotation, forward, false);

			const auto bank = unpack(palettes.bank[0], curve.bankConstant, 12) + inside * (unpack(palettes.bank[1], curve.bankLinear, 12)
				+ inside * (unpack(palettes.bank[2], curve.bankQuadratic, 14) + inside * unpack(palettes.bank[3], curve.bankCubic, 12)));
			const auto overshoot = std::max(fraction - 1.0f, 0.0f) * unpack_length(palettes.curveLength, curve.length);

			curve_frame result{.rotation = rotation};
			for (auto i = 0u; i < 3; i++)
			{
				result.right[i] = std::cos(bank) * right[i] - std::sin(bank) * up[i];
				result.up[i] = std::sin(bank) * right[i] + std::cos(bank) * up[i];
				result.position[i] = origin[i] + inside * (linear[i] + inside * (quadratic[i] + inside * cubic[i])) + overshoot * forward[i];
			}
			return result;
		}

		const GfxSplineCurve& find_curve(const GfxSplineDecal& decal, const GfxSplineDecalPalettes& palettes, const GfxSplineCurve* curves, const float distance)
		{
			auto next = decal.firstCurve + 1;
			const auto end = decal.firstCurve + decal.curveCount;
			while (next < end && unpack_length(palettes.curveStart, curves[next].start) <= distance)
			{
				next++;
			}
			return curves[next - 1];
		}

		vec3 orient(const unsigned int orientation, const float lateral, const float along)
		{
			switch (orientation)
			{
			case 1:
				return {-lateral, -along, 0.0f};
			case 2:
				return {along, -lateral, 0.0f};
			case 3:
				return {-along, lateral, 0.0f};
			case 4:
				return {0.0f, along, -lateral};
			case 5:
				return {0.0f, along, lateral};
			default:
				return {lateral, along, 0.0f};
			}
		}

		float get_edge_opacity(const float fade, const float fraction)
		{
			if (fade == 0.0f)
			{
				return 1.0f;
			}

			const auto value = std::clamp(fade < 0.0f ? (1.0f - fraction) / -fade : fraction / fade, 0.0f, 1.0f);
			return value * value * (3.0f - 2.0f * value);
		}
	}

	std::vector<std::vector<corner>> make_strip(const GfxWorldStaticModels& smodels, const unsigned int index)
	{
		if (index >= smodels.runtimeQueue1Count || !smodels.runtimeQueue1 || !smodels.runtimeQueue2 || !smodels.palettes)
		{
			throw std::runtime_error(std::format("terrain decal spline {} is not in the world", index));
		}

		const auto& decal = reinterpret_cast<const GfxSplineDecal*>(smodels.runtimeQueue1)[index];
		const auto* curves = reinterpret_cast<const GfxSplineCurve*>(smodels.runtimeQueue2);
		if (decal.palette >= smodels.paletteCount || decal.firstCurve + decal.curveCount > smodels.runtimeQueue2Count)
		{
			throw std::runtime_error(std::format("terrain decal spline {} has no curve", index));
		}

		const auto& palettes = reinterpret_cast<const GfxSplineDecalPalettes*>(smodels.palettes)[decal.palette];
		const auto scale = palettes.scales[decal.scale];
		const auto fade = unpack(palettes.edgeFade, decal.edgeFade, 10);
		const auto runs_along_u = (decal.orientation & 6) != 0;
		const auto distance_scale = unpack(palettes.distanceScale, decal.distanceScale, 16);
		const auto start = unpack_length(palettes.curveStart, decal.startDistance);

		std::vector<std::array<corner, 2>> rows;
		for (auto row = 0u; row <= decal.quadCount; row++)
		{
			auto& corners = rows.emplace_back();
			for (auto side = 0u; side < corners.size(); side++)
			{
				const auto across = side ? 1.0f : -1.0f;
				const auto progress = static_cast<float>(row) / decal.quadCount;
				const auto lateral = runs_along_u ? across : progress * 2.0f - 1.0f;
				const auto along = runs_along_u ? progress * 2.0f - 1.0f : across;
				const auto offset = orient(decal.orientation, 0.5f * palettes.widths[decal.width] * lateral, palettes.halfLengths[decal.halfLength] * along);
				const auto distance = (scale * offset[0] - palettes.alongOffsets[decal.alongOffset]) * distance_scale + start;
				const auto& curve = find_curve(decal, palettes, curves, distance);
				const auto fraction = (distance - unpack_length(palettes.curveStart, curve.start)) / unpack_length(palettes.curveLength, curve.length);
				const auto frame = get_frame(decal, palettes, curve, fraction);

				vec3 position{};
				for (auto axis = 0u; axis < 3; axis++)
				{
					position[axis] = frame.position[axis] + (scale * offset[1] + palettes.lateralOffsets[decal.lateralOffset]) * frame.right[axis]
						+ (scale * offset[2] + palettes.verticalOffsets[decal.verticalOffset]) * frame.up[axis];
				}
				position = rotate(frame.rotation, position, true);

				const auto inside = std::min(fraction, 1.0f);
				const auto opacity = unpack(palettes.opacity[0], curve.opacityConstant, 6) + inside * (unpack(palettes.opacity[1], curve.opacityLinear, 8)
					+ inside * (unpack(palettes.opacity[2], curve.opacityQuadratic, 9) + inside * unpack(palettes.opacity[3], curve.opacityCubic, 9)));
				corners[side] = {
					.position = {position[0] + curve.position[0], position[1] + curve.position[1]},
					.texture_coord = {(along + 1.0f) * 0.5f, (lateral + 1.0f) * 0.5f},
					.opacity = opacity * opacity * get_edge_opacity(fade, (decal.orientation & 5) == 1 ? 1.0f - progress : progress),
				};
			}
		}

		std::vector<std::vector<corner>> result;
		for (auto i = 0u; i + 1 < rows.size(); i++)
		{
			result.push_back({rows[i][0], rows[i][1], rows[i + 1][1]});
			result.push_back({rows[i][0], rows[i + 1][1], rows[i + 1][0]});
		}
		return result;
	}
}
