#include <std_include.hpp>
#include "dxil_text.hpp"

namespace dxil
{
	namespace
	{
		bool is_name_character(const char character)
		{
			return std::isalnum(static_cast<unsigned char>(character)) || character == '.' || character == '_' || character == '$' || character == '-';
		}

		std::size_t get_name_end(const std::string_view text, std::size_t position)
		{
			while (position < text.size() && is_name_character(text[position]))
			{
				position++;
			}

			return position;
		}

		std::string_view trim(std::string_view text)
		{
			while (!text.empty() && text.front() == ' ')
			{
				text.remove_prefix(1);
			}

			while (!text.empty() && (text.back() == ' ' || text.back() == '\r'))
			{
				text.remove_suffix(1);
			}

			return text;
		}

		std::string get_last_word(const std::string_view text)
		{
			const auto part = trim(text);
			const auto space = part.rfind(' ');
			return std::string(space == std::string_view::npos ? part : part.substr(space + 1));
		}

		std::vector<std::string> split_arguments(const std::string_view list)
		{
			std::vector<std::string> arguments;
			auto depth = 0;
			std::size_t begin = 0;
			for (std::size_t i = 0; i <= list.size(); i++)
			{
				const auto character = i < list.size() ? list[i] : ',';
				depth += character == '(' || character == '[' || character == '{' || character == '<';
				depth -= character == ')' || character == ']' || character == '}' || character == '>';
				if (character == ',' && depth == 0)
				{
					arguments.emplace_back(get_last_word(list.substr(begin, i - begin)));
					begin = i + 1;
				}
			}

			return arguments;
		}

		void read_phi(instruction& entry)
		{
			const std::string_view body = entry.body;
			for (auto open = body.find("[ "); open != std::string_view::npos; open = body.find("[ ", open + 2))
			{
				const auto comma = body.find(", %", open);
				const auto close = body.find(" ]", comma);
				entry.inputs.push_back({std::string(body.substr(open + 2, comma - open - 2)), std::string(body.substr(comma + 3, close - comma - 3))});
				if (entry.inputs.back().value.starts_with('%'))
				{
					entry.operands.emplace_back(entry.inputs.back().value);
				}
			}
		}

		void read_operands(instruction& entry)
		{
			const std::string_view body = entry.body;
			for (auto position = body.find('%'); position != std::string_view::npos; position = body.find('%', position + 1))
			{
				const auto end = get_name_end(body, position + 1);
				const auto name = body.substr(position, end - position);
				if (name.size() < 2 || name.starts_with("%dx.types."))
				{
					continue;
				}

				if (position >= 6 && body.substr(position - 6, 6) == "label ")
				{
					entry.targets.emplace_back(name.substr(1));
				}
				else
				{
					entry.operands.emplace_back(name);
				}
			}
		}

		instruction parse_instruction(const std::string_view line)
		{
			instruction entry{};
			auto text = trim(line);
			const auto assign = text.find(" = ");
			if (text.starts_with('%') && assign != std::string_view::npos)
			{
				entry.result = text.substr(0, assign);
				text = text.substr(assign + 3);
			}

			entry.body = text;
			entry.operation = text.substr(0, text.find(' '));
			if (entry.operation == "phi")
			{
				read_phi(entry);
				return entry;
			}

			read_operands(entry);
			const auto callee = text.find("@dx.op.");
			if (entry.operation == "call" && callee != std::string_view::npos)
			{
				const auto open = text.find('(', callee);
				entry.operation = text.substr(callee + 7, open - callee - 7);
				entry.arguments = split_arguments(text.substr(open + 1, text.rfind(')') - open - 1));
			}
			else if (entry.operation != "call")
			{
				entry.arguments = split_arguments(text.substr(std::min(text.size(), entry.operation.size() + 1)));
			}

			return entry;
		}

		std::string_view strip_line(std::string_view line)
		{
			const auto comment = line.find("  ; ");
			line = comment == std::string_view::npos ? line : line.substr(0, comment);
			const auto metadata = line.find(", !");
			return trim(metadata == std::string_view::npos ? line : line.substr(0, metadata));
		}

		std::optional<std::string> read_label(const std::string_view line)
		{
			constexpr std::string_view numbered = "; <label>:";
			if (line.starts_with(numbered))
			{
				return std::string(line.substr(numbered.size(), get_name_end(line, numbered.size()) - numbered.size()));
			}

			const auto end = get_name_end(line, 0);
			if (end && end < line.size() && line[end] == ':')
			{
				return std::string(line.substr(0, end));
			}

			return std::nullopt;
		}

		void link_function(function_text& function)
		{
			std::unordered_map<std::string, std::size_t> indices;
			for (std::size_t i = 0; i < function.blocks.size(); i++)
			{
				indices.emplace(function.blocks[i].name, i);
			}

			for (std::size_t i = 0; i < function.blocks.size(); i++)
			{
				auto& block = function.blocks[i];
				for (std::size_t n = 0; n < block.instructions.size(); n++)
				{
					auto& entry = block.instructions[n];
					entry.block = i;
					entry.position = n;
					if (!entry.result.empty())
					{
						function.values.emplace(entry.result, &entry);
					}

					for (const auto& operand : entry.operands)
					{
						auto& users = function.users[operand];
						if (users.empty() || users.back() != &entry)
						{
							users.emplace_back(&entry);
						}
					}

					for (const auto& target : entry.targets)
					{
						block.successors.emplace_back(indices.at(target));
					}
				}
			}
		}
	}

	bool instruction::is_call(const std::string_view name) const
	{
		return this->operation == name;
	}

	std::string_view instruction::argument(const std::size_t index) const
	{
		return index < this->arguments.size() ? std::string_view(this->arguments[index]) : std::string_view{};
	}

	const instruction* function_text::find(const std::string& value) const
	{
		const auto entry = this->values.find(value);
		return entry == this->values.end() ? nullptr : entry->second;
	}

	std::vector<signature_element> function_text::read_signature(const std::string_view name) const
	{
		std::vector<signature_element> elements;
		const auto title = std::format("; {} signature:\n", name);
		const auto begin = this->header.find(title);
		if (begin == std::string::npos)
		{
			return elements;
		}

		auto rows = 0;
		std::istringstream stream(this->header.substr(begin + title.size()));
		for (std::string line; std::getline(stream, line);)
		{
			std::istringstream words(line.starts_with(';') ? line.substr(1) : line);
			std::string semantic;
			std::string index;
			words >> semantic >> index;
			if (semantic.empty())
			{
				if (rows > 2)
				{
					break;
				}

				continue;
			}

			if (rows++ < 2)
			{
				continue;
			}

			std::string mask;
			for (std::string word; words >> word && word.find_first_not_of("xyzw") == std::string::npos;)
			{
				mask += word;
			}

			elements.push_back({semantic + index, mask});
		}

		return elements;
	}

	std::vector<std::vector<bool>> function_text::read_dominators() const
	{
		const auto count = this->blocks.size();
		std::vector<std::vector<std::size_t>> predecessors(count);
		for (std::size_t i = 0; i < count; i++)
		{
			for (const auto successor : this->blocks[i].successors)
			{
				predecessors[successor].emplace_back(i);
			}
		}

		std::vector<std::vector<bool>> dominators(count, std::vector<bool>(count, true));
		dominators[0].assign(count, false);
		dominators[0][0] = true;
		for (auto changed = true; changed;)
		{
			changed = false;
			for (std::size_t i = 1; i < count; i++)
			{
				std::vector<bool> merged(count, !predecessors[i].empty());
				for (const auto predecessor : predecessors[i])
				{
					for (std::size_t n = 0; n < count; n++)
					{
						merged[n] = merged[n] && dominators[predecessor][n];
					}
				}

				merged[i] = true;
				if (merged != dominators[i])
				{
					dominators[i] = std::move(merged);
					changed = true;
				}
			}
		}

		return dominators;
	}

	std::unique_ptr<function_text> parse_function(const std::string_view text)
	{
		const auto define = text.find("\ndefine ");
		const auto begin = text.find('\n', define + 1);
		const auto end = text.find("\n}\n", begin);
		if (define == std::string_view::npos || begin == std::string_view::npos || end == std::string_view::npos)
		{
			throw std::runtime_error("dxil: the module has no function");
		}

		auto function = std::make_unique<function_text>();
		function->header = text.substr(0, define + 1);
		function->definition = text.substr(define + 1, begin - define - 1);
		function->footer = text.substr(end + 3);
		function->blocks.push_back({"0"});

		std::string pending;
		for (auto position = begin + 1; position < end;)
		{
			const auto next = std::min(text.find('\n', position), end);
			const auto line = text.substr(position, next - position);
			position = next + 1;

			if (const auto label = read_label(line))
			{
				if (function->blocks.back().instructions.empty())
				{
					function->blocks.back().name = *label;
				}
				else
				{
					function->blocks.push_back({*label});
				}

				continue;
			}

			const auto code = strip_line(line);
			if (code.empty() || code.starts_with(';'))
			{
				continue;
			}

			pending += pending.empty() ? std::string(code) : " " + std::string(code);
			if (pending.starts_with("switch ") && !pending.ends_with(']'))
			{
				continue;
			}

			function->blocks.back().instructions.emplace_back(parse_instruction(pending));
			pending.clear();
		}

		link_function(*function);
		return function;
	}

	std::string replace_values(const std::string_view text, const std::function<std::string(const std::string&)>& replace)
	{
		std::string result;
		std::size_t position = 0;
		for (auto percent = text.find('%'); percent != std::string_view::npos; percent = text.find('%', position))
		{
			const auto end = get_name_end(text, percent + 1);
			const auto name = text.substr(percent, end - percent);
			result.append(text.substr(position, percent - position));
			result.append(name.size() < 2 || name.starts_with("%dx.types.") ? std::string(name) : replace(std::string(name)));
			position = end;
		}

		result.append(text.substr(position));
		return result;
	}
}
