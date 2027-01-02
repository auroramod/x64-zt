#pragma once

namespace zonetool::jup::converter::t10::material
{
	unsigned int convert_contents(unsigned int contents);
	void dump(Material* asset);
	std::uint64_t target_techset_flags(Material* asset);
	void dump(GfxDecalVolumeMaterial* asset);
	std::uint64_t reference_effect_material(const Material* asset, bool is_gpu, bool is_common);
	std::uint64_t reference_model_material(const Material* asset);
	std::uint64_t dump_glass_damage_material(const Material* asset);
	void dump_region_materials();
	void dump_missing_jup_materials();
	void request_source_image(std::uint64_t image);
	void dump_missing_jup_images();
	void dump_minimap_alias(const std::string& zone_name);
	void dump_donor_techsets(const std::string& zone_name);
	const zonetool::t10::GfxWorldWeatherVolumeLighting* stock_pbg_baseline();
	const zonetool::t10::ImpactTypeToImpactFxTable* stock_impact_table();
	const zonetool::t10::SurfaceFxTable* stock_surface_fx();
	void request_stock_techset(const std::string& zone_name, std::uint64_t techset);
	void register_donor_image(zonetool::t10::GfxImage* image);
	bool find_jup_grading_clut(const std::string& clut_name, const std::function<void(const GfxGradingClut*)>& callback);
}
