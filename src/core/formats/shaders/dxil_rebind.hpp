#pragma once

namespace dxil
{
	enum resource_class : std::uint32_t
	{
		resource_class_srv = 0,
		resource_class_uav = 1,
		resource_class_cbv = 2,
		resource_class_sampler = 3,
	};

	struct resource_binding
	{
		resource_class type;
		std::int32_t kind;
		std::int32_t space;
		std::int32_t lower_bound;
		std::int32_t count;
	};

	struct resource_slot
	{
		std::int32_t space;
		std::int32_t lower_bound;
	};

	using rebind_function = std::function<resource_slot(const resource_binding&)>;

	HMODULE load_compiler(const std::filesystem::path& game_folder = {});
	std::string lift_dxbc(std::string_view container);
	std::string disassemble(std::string_view container);
	std::string assemble(std::string_view text);
	std::string compile_pixel_shader(const std::string& source);
	std::string rebind_text(std::string_view text, const rebind_function& rebind);
	std::string rebind(std::string_view container, const rebind_function& rebind);
}
