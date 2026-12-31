#pragma once

namespace zonetool::iw8::converter::iw9::gfximage
{
	std::optional<unsigned char> convert_format(GfxPixelFormat format);
	std::optional<zonetool::iw9::GfxImageFlags> convert_flags(GfxImageFlags flags);
	zonetool::iw9::GfxImage* convert(const GfxImage* asset, utils::memory::allocator& allocator);
	void dump(GfxImage* asset);
	void dump_mask(GfxImage* asset);
	void dump_octahedron_sky(GfxImage* asset);
	zonetool::iw9::GfxImage* dump_multiply_alpha(const GfxImage* asset, utils::memory::allocator& allocator);
	zonetool::iw9::GfxImage* dump_mask_height(const GfxImage* asset, utils::memory::allocator& allocator);
	zonetool::iw9::GfxImage* dump_water_normal(const GfxImage* asset, utils::memory::allocator& allocator);
	std::pair<zonetool::iw9::GfxImage*, zonetool::iw9::GfxImage*> dump_additive_emissive_mask(const GfxImage* asset,
		utils::memory::allocator& allocator);
	std::optional<std::array<unsigned char, 4>> get_average_color(const GfxImage* asset);
	GfxImage* derive_color(const GfxImage* asset);
	GfxImage* derive_color_specular(const GfxImage* color, const GfxImage* specular, const std::array<float, 3>& tint, bool premultiply, bool packed,
		const GfxImage* coverage = nullptr);
	GfxImage* derive_foliage_transmission(const GfxImage* asset, const std::array<float, 3>& scale);
	GfxImage* derive_premultiplied(const GfxImage* asset);
	GfxImage* derive_masked_emissive(const GfxImage* color, const GfxImage* mask);
	GfxImage* derive_color_alpha(const GfxImage* color, const GfxImage* alpha);
	GfxImage* derive_opacity(const GfxImage* asset, bool cutout = false);
	GfxImage* derive_packed_alpha(const GfxImage* asset, bool cutout = false);
	GfxImage* derive_transmission(const GfxImage* asset, std::size_t channel);
	GfxImage* derive_reveal_mask(const GfxImage* coverage, const GfxImage* reveal);
	GfxImage* derive_packed_normal(const GfxImage* asset, bool has_occlusion);
	GfxImage* derive_normal(const GfxImage* normal, const GfxImage* specular, const GfxImage* occlusion);
	bool convert_cube_sky(GfxImage* asset, const std::array<std::array<float, 4>, 3>& axis, const std::array<float, 4>& scale);
	void reset();
}
