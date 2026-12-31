#pragma once

#include <utils/cryptography.hpp>

namespace zonetool::iw6::converter::h1::techset
{
	template <typename T>
	std::string get_program(const T* shader)
	{
		if (!shader || !shader->prog.loadDef.program)
		{
			return {};
		}

		return {reinterpret_cast<const char*>(shader->prog.loadDef.program), shader->prog.loadDef.programSize};
	}

	template <typename T>
	T* create_shader(const std::string& program, utils::memory::allocator& allocator)
	{
		auto* shader = allocator.allocate<T>();
		auto& load_def = shader->prog.loadDef;
		load_def.programSize = static_cast<unsigned int>(program.size());
		load_def.program = allocator.allocate_array<unsigned char>(program.size());
		std::memcpy(load_def.program, program.data(), program.size());

		const auto crc = utils::cryptography::crc32::compute(load_def.program, load_def.programSize);
		if constexpr (requires { load_def.microCodeCrc; })
		{
			load_def.microCodeCrc = crc;
		}

		shader->name = allocator.duplicate_string(std::format("{:08X}", crc));
		return shader;
	}
}
