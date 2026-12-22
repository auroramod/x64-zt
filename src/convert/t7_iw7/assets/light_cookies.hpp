#pragma once

namespace zonetool::t7
{
	namespace converter::iw7::light_cookies
	{
		struct slice
		{
			std::uint32_t width;
			std::uint32_t height;
			std::vector<float> rgba;
		};

		std::optional<slice> decode(const GfxImage* cookies, int index);

		std::string sun_cloud_keys(const GfxWorld* world);
	}
}
