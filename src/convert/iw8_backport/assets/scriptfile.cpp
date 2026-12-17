#include <std_include.hpp>
#include "../include.hpp"
#include "scriptfile.hpp"
#include "animtree.hpp"

#include <io/game_files.hpp>
#include <utils/compression.hpp>

namespace xsk::gsc::iw8
{
	extern std::array<std::pair<u8, opcode>, code_count> const code_list;
	extern std::array<std::pair<u16, char const*>, func_count> const func_list;
	extern std::array<std::pair<u16, char const*>, meth_count> const meth_list;
	extern std::array<std::pair<u32, char const*>, token_count> const token_list;
}

namespace zonetool::iw8::converter::backport::scriptfile
{
	gsc_120_context::gsc_120_context()
		: xsk::gsc::context(xsk::gsc::feature::str4 | xsk::gsc::feature::tok4 | xsk::gsc::feature::waitframe | xsk::gsc::feature::params
			| xsk::gsc::feature::boolfuncs | xsk::gsc::feature::boolnotand | xsk::gsc::feature::offs9 | xsk::gsc::feature::extension,
			xsk::gsc::engine::iw8, xsk::gsc::endian::little, xsk::gsc::system::pc64, xsk::gsc::instance::server, 0xE2C0)
	{
		for (const auto& [id, code] : xsk::gsc::iw8::code_list)
		{
			this->code_map_.insert({id, code});
			this->code_map_rev_.insert({code, id});
		}

		for (const auto& [id, name] : xsk::gsc::iw8::func_list)
		{
			this->func_map_.insert({id, name});
			this->func_map_rev_.insert({name, id});
		}

		for (const auto& [id, name] : xsk::gsc::iw8::meth_list)
		{
			this->meth_map_.insert({id, name});
			this->meth_map_rev_.insert({name, id});
		}

		for (const auto& [id, name] : xsk::gsc::iw8::token_list)
		{
			if (id <= this->string_count())
			{
				this->token_map_.insert({id, name});
				this->token_map_rev_.insert({name, id});
			}
		}
	}

	namespace
	{
		using xsk::gsc::opcode;

		std::vector<script_source> pending;

		xsk::gsc::context& source_context()
		{
			static std::once_flag once;
			static xsk::gsc::iw8::context ctx(xsk::gsc::instance::server);
			std::call_once(once, []
			{
				ctx.init(xsk::gsc::build::prod, {});
			});
			return ctx;
		}

		xsk::gsc::context& target_context()
		{
			static std::once_flag once;
			static gsc_120_context ctx;
			std::call_once(once, []
			{
				ctx.init(xsk::gsc::build::prod, {});
			});
			return ctx;
		}

		xsk::gsc::assembly::ptr disassemble(const ScriptFile* asset, xsk::gsc::context& ctx)
		{
			const auto stack = utils::compression::zlib::decompress(std::string(asset->buffer, asset->compressedLen));
			if (stack.size() != static_cast<std::size_t>(asset->len))
			{
				throw std::runtime_error(std::format("stack is {} bytes, expected {}", stack.size(), asset->len));
			}

			return ctx.disassembler().disassemble(reinterpret_cast<const std::uint8_t*>(asset->bytecode), asset->bytecodeLen,
				reinterpret_cast<const std::uint8_t*>(stack.data()), stack.size());
		}

		std::string script_text(std::string name)
		{
			if (name.ends_with(".gsc"))
			{
				name.resize(name.size() - 4);
			}

			if (!name.empty() && std::ranges::all_of(name, [](const char c) { return c >= '0' && c <= '9'; }))
			{
				return source_context().token_name(static_cast<std::uint32_t>(std::stoul(name)));
			}

			return name;
		}

		std::string token_key(const std::string& name)
		{
			const auto id = source_context().token_id(name);
			return id ? std::format("_id_{:04X}", id) : name;
		}

		std::string renamed_token(const std::string& name)
		{
			if (!name.starts_with("_id_") || name.size() < 5 || !std::all_of(name.begin() + 4, name.end(), [](const char c) { return std::isxdigit(static_cast<unsigned char>(c)); }))
			{
				return name;
			}

			if (std::stoul(name.substr(4), nullptr, 16) <= target_context().string_count())
			{
				return name;
			}

			return "_id167_" + name.substr(4);
		}

		std::string asset_name(const std::string& text)
		{
			if (const auto id = target_context().token_id(text))
			{
				return std::to_string(id);
			}

			return text + ".gsc";
		}

		bool is_field_opcode(const opcode op)
		{
			switch (op)
			{
			case opcode::OP_EvalSelfFieldVariable:
			case opcode::OP_SetLevelFieldVariableField:
			case opcode::OP_ClearFieldVariable:
			case opcode::OP_EvalFieldVariable:
			case opcode::OP_EvalFieldVariableRef:
			case opcode::OP_EvalLevelFieldVariable:
			case opcode::OP_SetAnimFieldVariableField:
			case opcode::OP_SetSelfFieldVariableField:
			case opcode::OP_EvalAnimFieldVariableRef:
			case opcode::OP_EvalLevelFieldVariableRef:
			case opcode::OP_EvalAnimFieldVariable:
			case opcode::OP_EvalSelfFieldVariableRef:
				return true;
			default:
				return false;
			}
		}

		std::optional<opcode> far_opcode(const opcode op)
		{
			switch (op)
			{
			case opcode::OP_GetLocalFunction:
				return opcode::OP_GetFarFunction;
			case opcode::OP_ScriptLocalFunctionCall:
				return opcode::OP_ScriptFarFunctionCall;
			case opcode::OP_ScriptLocalFunctionCall2:
				return opcode::OP_ScriptFarFunctionCall2;
			case opcode::OP_ScriptLocalMethodCall:
				return opcode::OP_ScriptFarMethodCall;
			case opcode::OP_ScriptLocalThreadCall:
				return opcode::OP_ScriptFarThreadCall;
			case opcode::OP_ScriptLocalChildThreadCall:
				return opcode::OP_ScriptFarChildThreadCall;
			case opcode::OP_ScriptLocalMethodThreadCall:
				return opcode::OP_ScriptFarMethodThreadCall;
			case opcode::OP_ScriptLocalMethodChildThreadCall:
				return opcode::OP_ScriptFarMethodChildThreadCall;
			default:
				return {};
			}
		}

		bool is_far_opcode(const opcode op)
		{
			switch (op)
			{
			case opcode::OP_GetFarFunction:
			case opcode::OP_ScriptFarFunctionCall:
			case opcode::OP_ScriptFarFunctionCall2:
			case opcode::OP_ScriptFarMethodCall:
			case opcode::OP_ScriptFarThreadCall:
			case opcode::OP_ScriptFarChildThreadCall:
			case opcode::OP_ScriptFarMethodThreadCall:
			case opcode::OP_ScriptFarMethodChildThreadCall:
				return true;
			default:
				return false;
			}
		}

		bool is_builtin_opcode(const opcode op)
		{
			switch (op)
			{
			case opcode::OP_CallBuiltin:
			case opcode::OP_CallBuiltin0:
			case opcode::OP_CallBuiltin1:
			case opcode::OP_CallBuiltin2:
			case opcode::OP_CallBuiltin3:
			case opcode::OP_CallBuiltin4:
			case opcode::OP_CallBuiltin5:
			case opcode::OP_CallBuiltinMethod:
			case opcode::OP_CallBuiltinMethod0:
			case opcode::OP_CallBuiltinMethod1:
			case opcode::OP_CallBuiltinMethod2:
			case opcode::OP_CallBuiltinMethod3:
			case opcode::OP_CallBuiltinMethod4:
			case opcode::OP_CallBuiltinMethod5:
			case opcode::OP_GetBuiltinFunction:
			case opcode::OP_GetBuiltinMethod:
				return true;
			default:
				return false;
			}
		}

		bool is_builtin_method_opcode(const opcode op)
		{
			switch (op)
			{
			case opcode::OP_CallBuiltinMethod:
			case opcode::OP_CallBuiltinMethod0:
			case opcode::OP_CallBuiltinMethod1:
			case opcode::OP_CallBuiltinMethod2:
			case opcode::OP_CallBuiltinMethod3:
			case opcode::OP_CallBuiltinMethod4:
			case opcode::OP_CallBuiltinMethod5:
			case opcode::OP_GetBuiltinMethod:
				return true;
			default:
				return false;
			}
		}

		bool is_target_builtin(const opcode op, const std::string& name)
		{
			auto& ctx = source_context();
			if (is_builtin_method_opcode(op))
			{
				const auto id = ctx.meth_id(name);
				return id >= 0x8000 && id < 0x8787; // 1.20 builtin ranges (0x12E0EE0)
			}

			const auto id = ctx.func_id(name);
			return id >= 1 && id < 0x419;
		}

		bool is_anim_tree_opcode(const opcode op)
		{
			return op == opcode::OP_GetAnimation || op == opcode::OP_GetAnimTree;
		}

		void resolve_anim_trees(xsk::gsc::assembly& assembly)
		{
			std::string tree;
			for (const auto& function : assembly.functions)
			{
				for (auto& instruction : function->instructions)
				{
					if (!is_anim_tree_opcode(instruction->opcode))
					{
						continue;
					}

					if (instruction->data[0].empty())
					{
						instruction->data[0] = tree;
					}
					else
					{
						tree = instruction->data[0];
					}
				}
			}
		}

		void compact_anim_trees(xsk::gsc::assembly& assembly)
		{
			std::string tree;
			for (const auto& function : assembly.functions)
			{
				for (auto& instruction : function->instructions)
				{
					if (!is_anim_tree_opcode(instruction->opcode))
					{
						continue;
					}

					if (instruction->data[0] == tree)
					{
						instruction->data[0].clear();
					}
					else
					{
						tree = instruction->data[0];
					}
				}
			}
		}

		script_source make_source(std::string name, xsk::gsc::assembly::ptr assembly, const bool in_zone)
		{
			script_source source{.name = std::move(name), .assembly = std::move(assembly), .in_zone = in_zone};
			source.text = script_text(source.name);
			resolve_anim_trees(*source.assembly);
			for (const auto& function : source.assembly->functions)
			{
				source.functions[token_key(function->name)] = function.get();
			}

			return source;
		}

		template <typename Callback>
		void read_zone_scripts(const std::string& zone_name, xsk::gsc::context& ctx, Callback&& callback)
		{
			for_each_zone_asset(zone_name, ASSET_TYPE_SCRIPTFILE, [&](void* header)
			{
				const auto* script = static_cast<const ScriptFile*>(header);
				try
				{
					callback(std::string(script->name), disassemble(script, ctx));
				}
				catch (const std::exception& e)
				{
					ZONETOOL_WARNING("Scriptfile \"%s\" in \"%s\" does not disassemble: %s", script->name, zone_name.data(), e.what());
				}
			});
		}

		void port_anim_trees(const std::string& script, xsk::gsc::assembly& assembly)
		{
			std::unordered_set<std::string> trees;
			for (const auto& function : assembly.functions)
			{
				for (const auto& instruction : function->instructions)
				{
					if (instruction->opcode != opcode::OP_GetAnimation)
					{
						continue;
					}

					const auto& tree = instruction->data[0];
					const auto& anim = instruction->data[1];
					if (animtree::needs_source_tree(tree, anim, script))
					{
						trees.insert(tree);
						animtree::request_anim(anim);
					}
				}
			}

			for (const auto& function : assembly.functions)
			{
				for (auto& instruction : function->instructions)
				{
					if (is_anim_tree_opcode(instruction->opcode) && trees.contains(instruction->data[0]))
					{
						instruction->data[0] = animtree::use_source_tree(instruction->data[0]);
					}
				}
			}
		}

		std::unordered_map<std::string, script_source> read_source_scripts()
		{
			std::unordered_map<std::string, script_source> sources;
			for (const auto* zone_name : {"common_base_mp", "global_mp", "common_br_mp"})
			{
				read_zone_scripts(zone_name, source_context(), [&](std::string name, xsk::gsc::assembly::ptr assembly)
				{
					auto source = make_source(std::move(name), std::move(assembly), false);
					const auto key = token_key(source.text);
					sources.insert_or_assign(key, std::move(source));
				});
			}

			for (auto& source : pending)
			{
				const auto key = token_key(source.text);
				sources.insert_or_assign(key, std::move(source));
			}

			pending.clear();
			return sources;
		}

		std::unordered_map<std::string, std::unordered_set<std::string>> read_target_functions()
		{
			auto previous_files = game_files::exchange(open_target_files());
			const auto _ = gsl::finally([&previous_files] { game_files::set(std::move(previous_files)); });

			std::unordered_map<std::string, std::unordered_set<std::string>> functions;
			for (const auto* zone_name : {"common_base_mp", "global_mp"})
			{
				read_zone_scripts(zone_name, target_context(), [&](const std::string& name, const xsk::gsc::assembly::ptr& assembly)
				{
					auto& names = functions[token_key(script_text(name))];
					for (const auto& function : assembly->functions)
					{
						names.insert(token_key(function->name));
					}
				});
			}

			return functions;
		}

		using ported_functions = std::unordered_map<std::string, std::unordered_set<std::string>>;

		ported_functions find_ported_functions(const std::unordered_map<std::string, script_source>& sources,
			const std::unordered_map<std::string, std::unordered_set<std::string>>& target)
		{
			ported_functions ported;
			std::set<std::pair<std::string, std::string>> visited;
			std::vector<std::pair<std::string, std::string>> queue;
			std::map<std::pair<std::string, std::string>, std::size_t> unresolved;

			for (const auto& [key, source] : sources)
			{
				if (source.in_zone)
				{
					for (const auto& function : source.functions | std::views::keys)
					{
						queue.emplace_back(key, function);
						visited.emplace(key, function);
					}
				}
			}

			const auto visit = [&](const std::string& file, const std::string& function)
			{
				const auto source = sources.find(file);
				const auto in_source = source != sources.end() && source->second.functions.contains(function);
				if (source != sources.end() && source->second.in_zone)
				{
					if (!in_source)
					{
						unresolved[{file, function}]++;
						return;
					}
				}
				else
				{
					const auto target_file = target.find(file);
					if (target_file != target.end() && target_file->second.contains(function))
					{
						return;
					}

					if (!in_source)
					{
						unresolved[{file, function}]++;
						return;
					}

					ported[file].insert(function);
				}

				if (visited.emplace(file, function).second)
				{
					queue.emplace_back(file, function);
				}
			};

			while (!queue.empty())
			{
				const auto [file, function] = queue.back();
				queue.pop_back();

				for (const auto& instruction : sources.at(file).functions.at(function)->instructions)
				{
					if (is_far_opcode(instruction->opcode))
					{
						visit(token_key(instruction->data[0]), token_key(instruction->data[1]));
					}
					else if (far_opcode(instruction->opcode))
					{
						visit(file, token_key(instruction->data[0]));
					}
				}
			}

			for (const auto& [reference, count] : unresolved)
			{
				ZONETOOL_WARNING("Scriptfile call to %s::%s (%zu calls) has no 1.67 or 1.20 function", reference.first.data(), reference.second.data(), count);
			}

			return ported;
		}

		std::string backport_text(const std::string& text)
		{
			return "backport/" + renamed_token(text);
		}

		void retarget_calls(xsk::gsc::function& function, const std::string& file, const ported_functions& ported,
			const std::unordered_map<std::string, script_source>& sources)
		{
			const auto is_ported = [&](const std::string& key, const std::string& name)
			{
				const auto entry = ported.find(key);
				return entry != ported.end() && entry->second.contains(token_key(name));
			};

			for (auto& instruction : function.instructions)
			{
				if (is_far_opcode(instruction->opcode))
				{
					const auto key = token_key(instruction->data[0]);
					if (is_ported(key, instruction->data[1]))
					{
						instruction->data[0] = backport_text(sources.at(key).text);
					}
				}
				else if (const auto far = far_opcode(instruction->opcode); far && !file.empty() && !is_ported(file, instruction->data[0]))
				{
					instruction->opcode = *far;
					instruction->data.insert(instruction->data.begin(), sources.at(file).text);
				}
			}
		}

		void rename_tokens(xsk::gsc::assembly& assembly)
		{
			for (auto& function : assembly.functions)
			{
				function->name = renamed_token(function->name);
				for (auto& instruction : function->instructions)
				{
					if (is_field_opcode(instruction->opcode) || far_opcode(instruction->opcode))
					{
						instruction->data[0] = renamed_token(instruction->data[0]);
					}
					else if (is_far_opcode(instruction->opcode))
					{
						instruction->data[0] = renamed_token(instruction->data[0]);
						instruction->data[1] = renamed_token(instruction->data[1]);
					}
				}
			}
		}

		std::size_t builtin_stack_pops(const xsk::gsc::instruction& instruction)
		{
			switch (instruction.opcode)
			{
			case opcode::OP_CallBuiltin:
				return std::stoul(instruction.data[1]);
			case opcode::OP_CallBuiltinMethod:
				return std::stoul(instruction.data[1]) + 1;
			case opcode::OP_CallBuiltin1:
			case opcode::OP_CallBuiltinMethod0:
				return 1;
			case opcode::OP_CallBuiltin2:
			case opcode::OP_CallBuiltinMethod1:
				return 2;
			case opcode::OP_CallBuiltin3:
			case opcode::OP_CallBuiltinMethod2:
				return 3;
			case opcode::OP_CallBuiltin4:
			case opcode::OP_CallBuiltinMethod3:
				return 4;
			case opcode::OP_CallBuiltin5:
			case opcode::OP_CallBuiltinMethod4:
				return 5;
			case opcode::OP_CallBuiltinMethod5:
				return 6;
			default:
				return 0;
			}
		}

		xsk::gsc::instruction::ptr make_instruction(const opcode op, const std::size_t index)
		{
			auto instruction = xsk::gsc::instruction::make();
			instruction->opcode = op;
			instruction->index = index;
			return instruction;
		}

		void drop_missing_builtins(const std::string& name, xsk::gsc::assembly& assembly)
		{
			std::map<std::string, std::size_t> dropped;
			auto inserted_index = std::numeric_limits<std::size_t>::max();
			for (const auto& function : assembly.functions)
			{
				auto& instructions = function->instructions;
				for (auto i = 0u; i < instructions.size(); ++i)
				{
					auto& instruction = instructions[i];
					if (!is_builtin_opcode(instruction->opcode) || is_target_builtin(instruction->opcode, instruction->data[0]))
					{
						continue;
					}

					dropped[instruction->data[0]]++;

					const auto pops = builtin_stack_pops(*instruction);
					const auto index = instruction->index;
					std::vector<xsk::gsc::instruction::ptr> replacement;
					for (auto j = 0u; j < pops; ++j)
					{
						replacement.emplace_back(make_instruction(opcode::OP_DecTop, replacement.empty() ? index : --inserted_index));
					}
					replacement.emplace_back(make_instruction(opcode::OP_GetUndefined, replacement.empty() ? index : --inserted_index));

					instructions.erase(instructions.begin() + i);
					instructions.insert(instructions.begin() + i, std::make_move_iterator(replacement.begin()), std::make_move_iterator(replacement.end()));
					i += static_cast<unsigned>(replacement.size()) - 1;
				}
			}

			for (const auto& [builtin, count] : dropped)
			{
				ZONETOOL_WARNING("Scriptfile \"%s\" calls builtin %s %zu times, 1.20 does not have it, the calls are dropped", name.data(), builtin.data(), count);
			}
		}

		void write_script(const std::string& name, xsk::gsc::assembly& assembly)
		{
			compact_anim_trees(assembly);
			auto& ctx = target_context();
			const auto text = source_context().printer().print(assembly);
			const auto parsed = ctx.parser().parse_assembly(text);
			const auto [bytecode_buffer, stack_buffer, devmap] = ctx.assembler().assemble(*parsed);

			std::string bytecode(reinterpret_cast<const char*>(bytecode_buffer.data), bytecode_buffer.size);
			const std::string stack(reinterpret_cast<const char*>(stack_buffer.data), stack_buffer.size);
			const auto compressed = utils::compression::zlib::compress(stack);

			ScriptFile asset{};
			asset.name = name.data();
			asset.compressedLen = static_cast<int>(compressed.size());
			asset.len = static_cast<int>(stack.size());
			asset.bytecodeLen = static_cast<int>(bytecode.size());
			asset.buffer = compressed.data();
			asset.bytecode = bytecode.data();
			zonetool::iw8::scriptfile::dump(&asset);
		}

		void write_zone_script(script_source& source, const ported_functions& ported,
			const std::unordered_map<std::string, script_source>& sources)
		{
			for (auto& function : source.assembly->functions)
			{
				retarget_calls(*function, {}, ported, sources);
			}

			rename_tokens(*source.assembly);
			drop_missing_builtins(source.name, *source.assembly);

			const auto name = asset_name(renamed_token(source.text));
			if (name != source.name)
			{
				rename_csv_row("scriptfile", source.name, name);
			}

			port_anim_trees(name, *source.assembly);
			write_script(name, *source.assembly);
		}

		void write_backport_script(const std::string& key, const std::unordered_set<std::string>& functions, script_source& source,
			const ported_functions& ported, const std::unordered_map<std::string, script_source>& sources)
		{
			auto assembly = xsk::gsc::assembly::make();
			for (auto& function : source.assembly->functions)
			{
				if (function && functions.contains(token_key(function->name)))
				{
					retarget_calls(*function, key, ported, sources);
					assembly->functions.emplace_back(std::move(function));
				}
			}

			rename_tokens(*assembly);
			drop_missing_builtins(source.name, *assembly);

			const auto name = backport_text(source.text) + ".gsc";
			add_csv_row("scriptfile", name);
			port_anim_trees(name, *assembly);
			write_script(name, *assembly);
		}
	}

	void dump(ScriptFile* asset)
	{
		if (!asset->bytecode || !asset->bytecodeLen || !asset->buffer)
		{
			zonetool::iw8::scriptfile::dump(asset);
			return;
		}

		try
		{
			pending.emplace_back(make_source(asset->name, disassemble(asset, source_context()), true));
		}
		catch (const std::exception& e)
		{
			ZONETOOL_WARNING("Scriptfile \"%s\" keeps its 1.64 stack: %s", asset->name, e.what());
			zonetool::iw8::scriptfile::dump(asset);
		}
	}

	void dump_pending()
	{
		if (pending.empty())
		{
			return;
		}

		ZONETOOL_INFO("Linking %zu scriptfiles against the IW8 1.20 scripts...", pending.size());
		auto sources = read_source_scripts();
		const auto target = read_target_functions();
		const auto ported = find_ported_functions(sources, target);

		auto ported_count = 0u;
		for (const auto& [key, functions] : ported)
		{
			ported_count += static_cast<unsigned>(functions.size());
		}

		ZONETOOL_INFO("Porting %u 1.67 functions in %zu scriptfiles", ported_count, ported.size());
		for (auto& source : sources | std::views::values)
		{
			if (source.in_zone)
			{
				write_zone_script(source, ported, sources);
			}
		}

		for (const auto& [key, functions] : ported)
		{
			write_backport_script(key, functions, sources.at(key), ported, sources);
		}
	}
}
