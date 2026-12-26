#include <std_include.hpp>
#include "../include.hpp"
#include "script.hpp"

#include <iw6/assets/scriptfile.hpp>

#include <utils/compression.hpp>
#include <utils/string.hpp>

#include <xsk/gsc/engine/iw5_pc.hpp>
#include <xsk/gsc/engine/iw6_pc.hpp>

namespace zonetool::iw5::converter::iw6
{
	namespace script
	{
		namespace
		{
			template <typename T>
			T& get_context()
			{
				static const auto context = []
				{
					auto result = std::make_unique<T>(xsk::gsc::instance::server);
					result->init(xsk::gsc::build::prod, {});
					return result;
				}();

				return *context;
			}
		}

		std::uint32_t token_id(const std::string& name)
		{
			return get_context<xsk::gsc::iw6_pc::context>().token_id(utils::string::to_lower(name));
		}

		bool is_engine_function(const std::string& name)
		{
			const auto& context = get_context<xsk::gsc::iw6_pc::context>();
			return context.func_exists(name) || context.meth_exists(name);
		}

		std::string source_name(const char* name)
		{
			std::string result = name;
			if (!result.empty() && std::ranges::all_of(result, [](const unsigned char c) { return std::isdigit(c) != 0; }))
			{
				result = get_context<xsk::gsc::iw5_pc::context>().token_name(std::strtoul(result.data(), nullptr, 10));
			}

			result = utils::string::to_lower(result);
			std::ranges::replace(result, '\\', '/');
			return result.ends_with(".gsc") ? result : result + ".gsc";
		}

		std::string asset_name(const std::string& name)
		{
			const auto id = get_context<xsk::gsc::iw5_pc::context>().token_id(name);
			return id ? std::to_string(id) : name;
		}

		std::string decompile(const ScriptFile* asset)
		{
			auto& context = get_context<xsk::gsc::iw5_pc::context>();
			const auto stack = utils::compression::zlib::decompress(
				{reinterpret_cast<const char*>(asset->buffer.get()), static_cast<std::size_t>(asset->compressedLen)});
			const auto* bytecode = asset->bytecode.get();
			const auto assembly = context.disassembler().disassemble(
				std::vector<std::uint8_t>{bytecode, bytecode + asset->bytecodeLen},
				std::vector<std::uint8_t>{stack.begin(), stack.end()});
			const auto source = context.printer().print(*context.decompiler().decompile(*assembly));
			return {source.begin(), source.end()};
		}

		std::string strip_comments(const std::string& source)
		{
			static const std::array<std::pair<const char*, const char*>, 3> comments = {{{"//", "\n"}, {"/*", "*/"}, {"/#", "#/"}}};

			std::string result;
			for (std::size_t i = 0; i < source.size();)
			{
				if (source[i] == '"')
				{
					const auto end = std::min(source.find('"', i + 1), source.size() - 1);
					result.append(source, i, end - i + 1);
					i = end + 1;
					continue;
				}

				const auto comment = std::ranges::find_if(comments, [&](const auto& pair) { return source.compare(i, 2, pair.first) == 0; });
				if (comment == comments.end())
				{
					result.push_back(source[i++]);
					continue;
				}

				const auto end = source.find(comment->second, i + 2);
				i = end == std::string::npos ? source.size() : end + (comment->second[0] == '\n' ? 0 : 2);
			}

			return result;
		}

		void dump(const std::string& name, const std::string& source)
		{
			auto& context = get_context<xsk::gsc::iw6_pc::context>();
			std::vector<std::uint8_t> data{source.begin(), source.end()};
			const auto assembly = context.compiler().compile(name + ".gsc", data);
			const auto [bytecode, stack, devmap] = context.assembler().assemble(*assembly);
			const auto buffer = utils::compression::zlib::compress({reinterpret_cast<const char*>(stack.data), stack.size});

			const auto id = token_id(name);
			const auto script_name = id ? std::to_string(id) : name;

			zonetool::iw6::ScriptFile script{};
			script.name = script_name.data();
			script.compressedLen = static_cast<int>(buffer.size());
			script.len = static_cast<int>(stack.size);
			script.bytecodeLen = static_cast<int>(bytecode.size);
			script.buffer = buffer.data();
			script.bytecode = reinterpret_cast<char*>(const_cast<std::uint8_t*>(bytecode.data));
			zonetool::iw6::scriptfile::dump(&script);
		}
	}
}
