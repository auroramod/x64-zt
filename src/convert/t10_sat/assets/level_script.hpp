#pragma once
#include "../include.hpp"

namespace zonetool::t10::converter::sat::level_script
{
	enum script_opcode : std::uint8_t
	{
		OP_EVAL_FIELD_VARIABLE_REF = 0x09,
		OP_GET_GAME_REF = 0x0B,
		OP_CHECK_CLEAR_PARAMS = 0x34,
		OP_END = 0x36,
		OP_SCRIPT_FUNCTION_CALL = 0x40,
		OP_CAST_FIELD_OBJECT = 0x45,
		OP_NOTIFY = 0x49,
		OP_CALL_BUILTIN_FUNCTION = 0x54,
		OP_PRE_SCRIPT_CALL = 0x55,
		OP_SET_VARIABLE_FIELD = 0x5A,
		OP_GET_STRING = 0x5C,
		OP_GET_LEVEL = 0x65,
		OP_EVAL_ARRAY_REF = 0x7F,
		OP_GET_HASH = 0x82,
		OP_DEC_TOP = 0x9A,
	};

	enum script_import_flags : std::uint8_t
	{
		IMPORT_SCRIPT_FUNCTION = 0x4,
		IMPORT_BUILTIN_FUNCTION = 0x8,
	};

	struct script_header
	{
		std::uint64_t magic;
		std::uint64_t name;
		std::uint64_t unknown10;
		std::uint16_t export_count;
		std::uint16_t unknown1A;
		std::uint16_t unknown1C;
		std::uint16_t import_count;
		std::uint16_t include_count;
		std::uint16_t string_count;
		std::uint32_t checksum;
		std::uint32_t flags;
		std::uint32_t unknown2C;
		std::uint32_t unknown30;
		std::uint32_t code_offset;
		std::uint32_t code_size;
		std::uint32_t unknown3C;
		std::uint32_t export_offset;
		std::uint32_t unknown44;
		std::uint32_t unknown48;
		std::uint32_t import_offset;
		std::uint32_t include_offset;
		std::uint32_t string_offset;
	}; static_assert(sizeof(script_header) == 0x58);

	struct script_export
	{
		std::uint64_t name;
		std::uint64_t script_namespace;
		std::uint64_t callback_namespace;
		std::uint32_t checksum;
		std::uint32_t address;
		std::uint8_t param_count;
		std::uint8_t flags;
		std::uint8_t padding[6];
	}; static_assert(sizeof(script_export) == 0x28);

	struct script_import
	{
		std::uint64_t name;
		std::uint64_t script_namespace;
		std::uint16_t address_count;
		std::uint8_t param_count;
		std::uint8_t flags;
		std::uint32_t padding;
		std::uint32_t address;
	};

	struct script_string
	{
		std::string value;
		std::uint32_t address;
	};

	struct script_code
	{
		std::vector<std::uint8_t> bytes;
		std::vector<script_import> imports;
		std::vector<script_string> strings;
	};

	void dump(const std::string& map);
}
