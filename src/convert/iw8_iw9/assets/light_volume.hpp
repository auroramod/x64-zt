#pragma once

namespace zonetool::iw8::converter::iw9::light_volume
{
	using dimensions = std::array<unsigned int, 3>;
	using sh_probe = std::array<float, 27>;

	struct model_shape
	{
		std::vector<std::array<float, 3>> positions;
		std::vector<unsigned int> vertices;
	};

	struct volume
	{
		const model_shape* shape{};
		unsigned int first_probe{};
		unsigned int probe_count{};
		std::vector<float> luminance;
		float area{};
		dimensions size{1, 1, 1};
		dimensions start{};
		float error{};
	};

	struct growth
	{
		float gain;
		unsigned int volume;
		dimensions size;
		float error;

		bool operator<(const growth& other) const
		{
			return this->gain < other.gain;
		}
	};

	bool refine(const GfxWorld* world, const GfxGpuLightGridTransientData& source, zonetool::iw9::GfxTransientLightGrid& result,
		utils::memory::allocator& allocator);
}
