#include <std_include.hpp>
#include "level_script.hpp"

namespace zonetool::t10::converter::sat::level_script
{
	namespace
	{
		const std::uint64_t includes[] = {0x054823A29593228C, 0x7D419D1DFD062946};
		constexpr auto export_count = 2u;
		constexpr auto import_size = 0x1Cu;
		constexpr auto code_offset = static_cast<std::uint32_t>(sizeof(script_header) + sizeof(includes) + export_count * sizeof(script_export));

		constexpr auto main_function = 0xA162A529A3F7947Bull;

		std::uint64_t hash_script_name(const std::string_view name)
		{
			auto hash = 0x1C2F2E3C8A257D07ull;
			const auto add = [&](const std::string_view text)
			{
				for (const auto c : text)
				{
					hash = (hash ^ static_cast<std::uint8_t>(c)) * 0x10000000233ull;
				}
			};

			add(name.substr(0, 1));
			add("zt@f3yp(d[kkd=_@");
			add(name.substr(1));
			return hash;
		}

		template <typename T>
		void append(std::vector<std::uint8_t>& data, const T& value)
		{
			const auto* bytes = reinterpret_cast<const std::uint8_t*>(&value);
			data.insert(data.end(), bytes, bytes + sizeof(T));
		}

		std::uint32_t get_address(const script_code& code)
		{
			return code_offset + static_cast<std::uint32_t>(code.bytes.size());
		}

		void add_opcodes(script_code& code, const std::initializer_list<std::uint8_t> opcodes)
		{
			code.bytes.insert(code.bytes.end(), opcodes);
		}

		void align_code(script_code& code, const std::size_t alignment)
		{
			code.bytes.resize((code.bytes.size() + alignment - 1) / alignment * alignment);
		}

		void push_string(script_code& code, const std::string& value)
		{
			add_opcodes(code, {OP_GET_STRING});
			code.strings.emplace_back(value, get_address(code));
			append(code.bytes, 0u);
		}

		void call_script(script_code& code, const std::uint64_t script_namespace, const std::uint64_t name, const std::uint8_t param_count)
		{
			add_opcodes(code, {OP_SCRIPT_FUNCTION_CALL});
			code.imports.push_back({name, script_namespace, 1, param_count, IMPORT_SCRIPT_FUNCTION, 0, get_address(code)});
			append(code.bytes, 0u);
			add_opcodes(code, {OP_DEC_TOP});
		}

		void set_game_value(script_code& code, const std::string& key, const std::string& value)
		{
			push_string(code, value);
			push_string(code, key);
			add_opcodes(code, {OP_GET_GAME_REF, OP_EVAL_ARRAY_REF, OP_SET_VARIABLE_FIELD});
		}

		void add_level_setup(script_code& code, const std::string& map, const std::uint64_t script_namespace)
		{
			add_opcodes(code, {OP_PRE_SCRIPT_CALL});
			call_script(code, 0x954459BFEF7F119E, main_function, 0);

			add_opcodes(code, {OP_PRE_SCRIPT_CALL});
			push_string(code, "targetname");
			push_string(code, "OutOfBounds");
			add_opcodes(code, {OP_CALL_BUILTIN_FUNCTION});
			code.imports.push_back({0x5AA6763DDA3AAD84, script_namespace, 1, 2, IMPORT_BUILTIN_FUNCTION, 0, get_address(code)}); // getent
			append(code.bytes, std::uint16_t{});
			add_opcodes(code, {OP_GET_LEVEL, OP_CAST_FIELD_OBJECT, OP_EVAL_FIELD_VARIABLE_REF});
			append(code.bytes, 0xA23520F297717B1Full);
			add_opcodes(code, {OP_SET_VARIABLE_FIELD});

			add_opcodes(code, {OP_PRE_SCRIPT_CALL});
			push_string(code, "compass_map_" + map);
			call_script(code, 0xE86929285B66D162, 0x2F4A2B364494BF42, 1); // setupminimap

			set_game_value(code, "attackers", "allies");
			set_game_value(code, "defenders", "axis");
			set_game_value(code, "allies_outfit", "urban");
			set_game_value(code, "axis_outfit", "woodland");
		}

		std::vector<std::uint8_t> create_script(const std::string& map, const std::string& script, const bool is_level_script)
		{
			const auto script_namespace = hash_script_name(script);
			script_code code;

			const auto notify_address = get_address(code);
			add_opcodes(code, {OP_CHECK_CLEAR_PARAMS, OP_PRE_SCRIPT_CALL, OP_GET_HASH});
			append(code.bytes, 0x652A4288FE9A3929ull);
			add_opcodes(code, {OP_GET_LEVEL, OP_NOTIFY, OP_END});
			align_code(code, 0x20);

			const auto main_address = get_address(code);
			add_opcodes(code, {OP_CHECK_CLEAR_PARAMS});
			if (is_level_script)
			{
				add_level_setup(code, map, script_namespace);
			}
			add_opcodes(code, {OP_END});

			std::vector<std::uint8_t> texts;
			std::vector<std::uint8_t> strings;
			const auto text_offset = get_address(code);
			for (const auto& string : code.strings)
			{
				append(strings, text_offset + static_cast<std::uint32_t>(texts.size()));
				append(strings, 1u);
				append(strings, string.address);
				texts.insert(texts.end(), string.value.begin(), string.value.end());
				texts.push_back(0);
			}

			script_header header{};
			header.magic = 0xA0D4353471A;
			header.name = target::xhash(std::format("scripts/mp/maps/{}/{}.gsc", map, script)).value;
			header.export_count = export_count;
			header.import_count = static_cast<std::uint16_t>(code.imports.size());
			header.include_count = static_cast<std::uint16_t>(std::size(includes));
			header.string_count = static_cast<std::uint16_t>(code.strings.size());
			header.checksum = 0x2F6BD24A;
			header.include_offset = sizeof(script_header);
			header.export_offset = header.include_offset + sizeof(includes);
			header.code_offset = code_offset;
			header.code_size = static_cast<std::uint32_t>(code.bytes.size());
			header.string_offset = text_offset + static_cast<std::uint32_t>(texts.size());
			header.import_offset = header.string_offset + static_cast<std::uint32_t>(strings.size());
			header.unknown2C = header.import_offset;
			header.unknown30 = header.import_offset;
			header.unknown3C = header.import_offset + header.import_count * import_size;
			header.unknown48 = header.unknown3C;

			std::vector<std::uint8_t> result;
			append(result, header);
			append(result, includes);
			append(result, script_export{0xD7F6822806F9AFF9, script_namespace, 0, 0x0F28BAFC, notify_address, 0, 0x15});
			append(result, script_export{main_function, script_namespace, 0, 0x038BE2DA, main_address});
			result.insert(result.end(), code.bytes.begin(), code.bytes.end());
			result.insert(result.end(), texts.begin(), texts.end());
			result.insert(result.end(), strings.begin(), strings.end());
			for (const auto& import : code.imports)
			{
				const auto* bytes = reinterpret_cast<const std::uint8_t*>(&import);
				result.insert(result.end(), bytes, bytes + import_size);
			}

			return result;
		}
	}

	void dump(const std::string& map)
	{
		for (const auto* suffix : {"", "_fx", "_lighting", "_precache"})
		{
			auto script = create_script(map, map + suffix, !*suffix);

			target::GscObj result{};
			result.name.value = reinterpret_cast<const script_header*>(script.data())->name;
			result.len = static_cast<unsigned int>(script.size());
			result.buffer = script.data();
			dump_target<target::gsc_obj>(target::ASSET_TYPE_GSCOBJ, &result);
		}
	}
}
