#pragma once

namespace zonetool::iw8::converter::backport::techset
{
	enum class match
	{
		exact,
		stripped,
		closest,
	};

	struct mapping
	{
		std::string name;
		match kind;
	};

	void load_catalog();
	std::optional<mapping> map(const Material* material);
	std::vector<std::uint16_t> required_textures(const std::string& name);
	void use(const std::string& name, bool needs_file);
	void dump_used();
}
