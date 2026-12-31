#include <std_include.hpp>
#include "level_script.hpp"

#include <utils/compression.hpp>

#include <algorithm>
#include <optional>
#include <regex>
#include <span>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace zonetool::convert::h1_iw7::level_script
{
	namespace
	{
		using name_set = std::set<std::string>;
		using line_list = std::vector<std::string>;
		using function_map = std::unordered_map<std::string, line_list>;

		std::size_t get_indent(const std::string& line)
		{
			return line.find_first_not_of(' ');
		}

		std::string trim_indent(const std::string& line)
		{
			return line.substr(get_indent(line));
		}

		function_map read_functions(const std::string& source)
		{
			const std::regex header_re(R"(^(\w+)\s*\([^)]*\)$)");

			function_map functions;
			std::string name;
			std::istringstream stream(source);
			for (std::string line; std::getline(stream, line);)
			{
				line.erase(line.find_last_not_of(" \r") + 1);
				if (std::smatch match; std::regex_match(line, match, header_re))
				{
					name = match[1].str();
				}
				else if (!line.empty() && line.front() == ' ')
				{
					functions[name].emplace_back(line);
				}
			}

			return functions;
		}

		bool stops_start(const std::string& line)
		{
			static const std::regex stop_re(R"(\b(?:wait|waittill\w*|flag_wait\w*|return)\b)");
			return trim_indent(line) != "wait 0.05;" && std::regex_search(line, stop_re); // one server frame
		}

		std::size_t get_block_size(const std::span<const std::string> lines, const std::size_t indent)
		{
			const auto end = std::ranges::find_if(lines, [&](const std::string& line)
			{
				const auto text = trim_indent(line);
				return get_indent(line) <= indent && text != "{" && text != "}";
			});
			return static_cast<std::size_t>(end - lines.begin());
		}

		std::span<const std::string> get_body(std::span<const std::string> block, const std::size_t indent)
		{
			if (!block.empty() && get_indent(block.front()) == indent)
			{
				block = block.subspan(1, block.size() - 2);
			}

			return block;
		}

		name_set find_in_block(const function_map& functions, std::span<const std::string> lines, name_set& visited, bool& is_stopped);

		name_set find_in_function(const function_map& functions, const std::string& name, name_set& visited, bool& is_stopped)
		{
			const auto function = functions.find(name);
			if (function == functions.end() || !visited.insert(name).second)
			{
				return {};
			}

			return find_in_block(functions, function->second, visited, is_stopped);
		}

		name_set find_in_branches(const function_map& functions, std::span<const std::string>& lines, const std::size_t indent,
			name_set& visited, bool& is_stopped)
		{
			std::optional<name_set> common;
			auto is_last = false;
			do
			{
				is_last = trim_indent(lines.front()) == "else";
				const auto size = get_block_size(lines.subspan(1), indent);
				auto branch_visited = visited;
				auto is_branch_stopped = false;
				const auto names = find_in_block(functions, get_body(lines.subspan(1, size), indent), branch_visited, is_branch_stopped);
				is_stopped |= is_branch_stopped;
				if (!common)
				{
					common = names;
				}
				else
				{
					std::erase_if(*common, [&](const std::string& name) { return !names.contains(name); });
				}

				lines = lines.subspan(size + 1);
			}
			while (!is_last && !lines.empty() && trim_indent(lines.front()).starts_with("else"));

			return is_last ? *common : name_set{};
		}

		name_set find_in_block(const function_map& functions, std::span<const std::string> lines, name_set& visited, bool& is_stopped)
		{
			static const std::regex loop_re(R"(^(?:for|foreach|while|switch|do)\b)");
			static const std::regex getent_re(R"re(^(\w+) = getent\( "([^"]+)", "targetname" \);$)re");
			static const std::regex delete_re(R"re(^(?:getent\( "([^"]+)", "targetname" \)|(\w+)) delete\(\);$)re");
			static const std::regex call_re(R"(^(?:(?:level |self )?(thread ))?(\w+)\()");

			name_set names;
			std::unordered_map<std::string, std::string> entities;
			const auto indent = lines.empty() ? 0 : get_indent(lines.front());

			while (!lines.empty() && !is_stopped)
			{
				const auto text = trim_indent(lines.front());
				if (text.starts_with("if "))
				{
					names.merge(find_in_branches(functions, lines, indent, visited, is_stopped));
					continue;
				}

				const auto size = get_block_size(lines.subspan(1), indent) + 1;
				std::smatch match;
				if (std::regex_search(text, loop_re))
				{
					is_stopped = std::ranges::any_of(lines.subspan(0, size), stops_start);
				}
				else if (std::regex_match(text, match, getent_re))
				{
					entities[match[1].str()] = match[2].str();
				}
				else if (std::regex_match(text, match, delete_re))
				{
					const auto entity = entities.find(match[2].str());
					if (match[1].matched)
					{
						names.insert(match[1].str());
					}
					else if (entity != entities.end())
					{
						names.insert(entity->second);
					}
				}
				else if (std::regex_search(text, match, call_re) && functions.contains(match[2].str()))
				{
					auto is_call_stopped = false;
					names.merge(find_in_function(functions, match[2].str(), visited, is_call_stopped));
					is_stopped = is_call_stopped && !match[1].matched;
				}
				else
				{
					is_stopped = stops_start(text);
				}

				lines = lines.subspan(size);
			}

			return names;
		}
	}

	bool is_animated_model(const std::string& path)
	{
		return path.starts_with("maps/animated_models/");
	}

	bool is_shared(const std::string& path)
	{
		return path == "common_scripts/_destructible" || path == "common_scripts/_pipes" || path == "common_scripts/utility"
			|| path == "maps/mp/_explosive_barrels" || path == "maps/mp/gametypes/_shellshock"
			|| path.starts_with("destructible_scripts/") || is_animated_model(path);
	}

	std::string get_text(const zonetool::h1::RawFile* asset)
	{
		if (!asset->buffer)
		{
			return {};
		}

		if (!asset->compressedLen)
		{
			return {asset->buffer, static_cast<std::size_t>(asset->len)};
		}

		return utils::compression::zlib::decompress({asset->buffer, static_cast<std::size_t>(asset->compressedLen)});
	}

	std::string read(const std::string& path)
	{
		const auto* asset = zonetool::h1::db_find_x_asset_header_safe(zonetool::h1::ASSET_TYPE_RAWFILE, path).rawfile;
		return asset ? get_text(asset) : "";
	}

	std::set<std::string> find_start_deletes(const std::string& source)
	{
		name_set visited;
		auto is_stopped = false;
		return find_in_function(read_functions(source), "main", visited, is_stopped);
	}

	std::string port_plant_dvars(const std::string& source)
	{
		static const std::regex dvar_re(R"re(setdvar\( "(r_reactiveMotion\w+)", "?(-?[0-9.]+)"? \))re", std::regex::icase);

		std::string text;
		for (std::sregex_iterator i(source.begin(), source.end(), dvar_re), end; i != end; ++i)
		{
			text += std::format("\n    setdvar( \"{}\", {} );", (*i)[1].str(), (*i)[2].str());
		}

		return text;
	}
}
