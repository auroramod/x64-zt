#pragma once

namespace zonetool::iw8::converter::iw9::iw7_material
{
	struct layer_images
	{
		const GfxImage* color;
		const GfxImage* specular;
		const GfxImage* normal;
		const GfxImage* occlusion;
		const GfxImage* emissive;
		const GfxImage* mask;
		const GfxImage* reveal;
		const GfxImage* absorption;
	};

	struct techset_traits
	{
		std::string prefix;
		std::vector<std::string> tokens;
		std::vector<std::vector<std::string>> layers;
		const MaterialTechniqueSet* source;
		bool two_sided;
	};

	void restore_stock_layouts();
	const float* find_feather_parms(const Material* asset);
	bool is_restored(const Material* asset);
	bool is_replaced(const GfxImage* asset);
}
