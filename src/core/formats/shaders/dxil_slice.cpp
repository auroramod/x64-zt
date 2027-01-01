#include <std_include.hpp>
#include "dxil_slice.hpp"

namespace dxil
{
	namespace
	{
		bool add_unoccluded_factor(const function_text& function, ambient_term& ambient, const std::string& value)
		{
			if (ambient.unoccluded.contains(value))
			{
				return true;
			}

			const auto* entry = function.find(value);
			if (!entry || entry->operation != "fmul")
			{
				return false;
			}

			const auto found = std::ranges::any_of(entry->operands, [&](const std::string& operand) { return add_unoccluded_factor(function, ambient, operand); });
			if (found)
			{
				ambient.unoccluded.emplace(value, "%v" + value.substr(1));
			}

			return found;
		}

		std::string find_bounce_product(const function_text& function, const instruction& bounce)
		{
			const auto* user = &bounce;
			do
			{
				const auto next = find_users(function, user->result);
				if (next.size() != 1)
				{
					throw std::runtime_error("the lighting shader has a different ambient bounce");
				}

				user = next.front();
			}
			while (user->operation != "fmul");
			return user->result;
		}

		constexpr std::string_view zero = "0.000000e+00";
		constexpr std::string_view one = "1.000000e+00";

		const instruction* find_operand(const function_text& function, const instruction& entry, const std::string_view operation)
		{
			for (const auto& operand : entry.operands)
			{
				const auto* source = function.find(operand);
				if (source && source->operation == operation)
				{
					return source;
				}
			}

			return nullptr;
		}

		std::string find_scaled_sample(const function_text& function, const instruction& saturate)
		{
			const auto* offset = find_operand(function, saturate, "fadd");
			const auto* scale = offset ? find_operand(function, *offset, "fmul") : nullptr;
			for (const auto& operand : scale ? scale->operands : std::vector<std::string>{})
			{
				const auto* value = function.find(operand);
				if (value && value->operation == "extractvalue" && find_operand(function, *value, "sampleGrad.f32"))
				{
					return operand;
				}
			}

			return {};
		}

		bool has_optional_factor(const function_text& function, const instruction& product)
		{
			const auto* factor = find_operand(function, product, "select");
			return factor && factor->body.ends_with("float 1.000000e+00");
		}

		std::size_t find_last_block(const function_text& function, const std::vector<std::string>& roots)
		{
			const auto dominators = function.read_dominators();
			std::size_t last = 0;
			for (const auto& value : roots)
			{
				const auto* entry = function.find(value);
				if (entry && std::ranges::count(dominators[entry->block], true) > std::ranges::count(dominators[last], true))
				{
					last = entry->block;
				}
			}

			for (const auto& value : roots)
			{
				const auto* entry = function.find(value);
				if (entry && !dominators[last][entry->block])
				{
					throw std::runtime_error("dxil: a slice root is conditional");
				}
			}

			return last;
		}

		std::vector<std::size_t> find_region(const function_text& function, const std::size_t last)
		{
			std::set<std::size_t> region{last};
			for (auto changed = true; changed;)
			{
				changed = false;
				for (std::size_t i = 0; i < function.blocks.size(); i++)
				{
					changed |= std::ranges::any_of(function.blocks[i].successors, [&](const std::size_t next) { return region.contains(next); })
						&& region.emplace(i).second;
				}
			}

			for (const auto block : region)
			{
				if (block != last && std::ranges::any_of(function.blocks[block].successors, [&](const std::size_t next) { return !region.contains(next); }))
				{
					throw std::runtime_error("dxil: the code slice has an exit");
				}
			}

			return {region.begin(), region.end()};
		}

		struct branch_span
		{
			std::size_t join;
			std::set<std::size_t> blocks;
		};

		std::map<std::size_t, branch_span> find_branch_spans(const function_text& function, const std::vector<std::size_t>& region, const std::size_t last)
		{
			const std::set<std::size_t> all(region.begin(), region.end());
			std::map<std::size_t, std::set<std::size_t>> post_dominators;
			for (const auto block : region)
			{
				post_dominators[block] = block == last ? std::set{last} : all;
			}

			for (auto changed = true; changed;)
			{
				changed = false;
				for (const auto block : region | std::views::reverse)
				{
					if (block == last)
					{
						continue;
					}

					auto merged = all;
					for (const auto next : function.blocks[block].successors)
					{
						std::erase_if(merged, [&](const std::size_t entry) { return !post_dominators[next].contains(entry); });
					}

					merged.emplace(block);
					if (merged != post_dominators[block])
					{
						post_dominators[block] = std::move(merged);
						changed = true;
					}
				}
			}

			std::map<std::size_t, branch_span> spans;
			for (const auto block : region)
			{
				const auto& successors = function.blocks[block].successors;
				if (block == last || std::set(successors.begin(), successors.end()).size() < 2)
				{
					continue;
				}

				auto merge = last;
				for (const auto candidate : post_dominators[block])
				{
					if (candidate != block && post_dominators[candidate].size() > post_dominators[merge].size())
					{
						merge = candidate;
					}
				}

				spans[block].join = merge;
				auto& span = spans[block].blocks;
				auto pending = successors;
				while (!pending.empty())
				{
					const auto next = pending.back();
					pending.pop_back();
					if (span.emplace(next).second && next != merge)
					{
						pending.insert(pending.end(), function.blocks[next].successors.begin(), function.blocks[next].successors.end());
					}
				}
			}

			return spans;
		}

		std::string find_line(const std::string& text, const std::string_view begin, const std::string_view part)
		{
			std::istringstream stream(text);
			for (std::string line; std::getline(stream, line);)
			{
				if (line.starts_with(begin) && line.find(part) != std::string::npos)
				{
					return line;
				}
			}

			return {};
		}

		std::string copy_attribute(const function_text& source, const function_text& target, const std::string& reference)
		{
			const auto definition = find_line(source.footer, std::format("attributes {} = ", reference), "{");
			const auto line = find_line(target.footer, "attributes #", definition.substr(definition.find("= {")));
			if (line.empty())
			{
				throw std::runtime_error("dxil: the target module has no attribute " + definition);
			}

			return line.substr(11, line.find(' ', 11) - 11);
		}
	}

	value_set collect_values(const function_text& function, const std::vector<std::string>& roots, const value_resolver& resolve)
	{
		value_set values;
		auto pending = roots;
		while (!pending.empty())
		{
			const auto value = resolve ? resolve(pending.back()) : pending.back();
			pending.pop_back();
			const auto* entry = function.find(value);
			if (entry && values.emplace(value).second)
			{
				pending.insert(pending.end(), entry->operands.begin(), entry->operands.end());
			}
		}

		return values;
	}

	code_slice slice_values(const function_text& function, const std::vector<std::string>& roots, const value_resolver& resolve)
	{
		return slice_block(function, find_last_block(function, roots), roots, resolve);
	}

	code_slice slice_block(const function_text& function, const std::size_t last_block, const std::vector<std::string>& roots, const value_resolver& resolve)
	{
		code_slice slice{};
		slice.last_block = last_block;
		slice.blocks = find_region(function, slice.last_block);
		slice.values = collect_values(function, roots, resolve);
		const auto spans = find_branch_spans(function, slice.blocks, slice.last_block);
		for (const auto& [block, span] : spans)
		{
			slice.joins.emplace(block, span.join);
		}

		for (auto changed = true; changed;)
		{
			changed = false;
			std::set<std::size_t> phi_blocks;
			for (const auto& value : slice.values)
			{
				const auto* entry = function.find(value);
				if (entry->operation == "phi")
				{
					phi_blocks.emplace(entry->block);
				}
			}

			for (const auto& [block, span] : spans)
			{
				if (std::ranges::any_of(phi_blocks, [&](const std::size_t phi) { return span.blocks.contains(phi); }) && slice.live_branches.emplace(block).second)
				{
					slice.values.merge(collect_values(function, function.blocks[block].instructions.back().operands, resolve));
					changed = true;
				}
			}
		}

		return slice;
	}

	std::vector<const instruction*> find_users(const function_text& function, const std::string& value)
	{
		std::vector<const instruction*> users;
		if (const auto entry = function.users.find(value); entry != function.users.end())
		{
			std::ranges::copy_if(entry->second, std::back_inserter(users), [](const instruction* user) { return !user->result.empty(); });
		}

		return users;
	}

	std::string copy_types(const function_text& source, const function_text& target)
	{
		std::string text;
		std::istringstream stream(source.header);
		for (std::string line; std::getline(stream, line);)
		{
			const auto name = line.substr(0, line.find(" = type"));
			if (line.starts_with("%dx.types.") && name.size() != line.size() && target.header.find("\n" + name + " = type") == std::string::npos)
			{
				text += line + "\n";
			}
		}

		return text;
	}

	std::string copy_declarations(const function_text& source, const function_text& target, const std::set<std::string>& operations)
	{
		std::string text;
		for (const auto& operation : operations)
		{
			const auto name = std::format("@dx.op.{}(", operation);
			if (target.footer.find(name) != std::string::npos)
			{
				continue;
			}

			const auto line = find_line(source.footer, "declare ", name);
			if (line.empty())
			{
				throw std::runtime_error("dxil: no declaration of " + operation);
			}

			const auto attribute = line.rfind('#');
			text += line.substr(0, attribute) + copy_attribute(source, target, line.substr(attribute)) + "\n";
		}

		return text;
	}

	ambient_term find_ambient_term(const function_text& function)
	{
		ambient_term ambient{};
		for_each_instruction(function, [&](const instruction& entry)
		{
			if (!entry.is_call("binary.f32") || entry.argument(0) != "36" || entry.operands.size() != 2)
			{
				return;
			}

			const auto screen = std::ranges::find_if(entry.operands, [&](const std::string& operand)
			{
				const auto* source = function.find(operand);
				return source && source->operation == "fadd";
			});

			const auto users = find_users(function, entry.result);
			const auto inverse = std::ranges::find_if(users, [](const instruction* user) { return user->operation == "fsub" && user->argument(0) == "1.000000e+00"; });
			if (screen == entry.operands.end() || inverse == users.end())
			{
				return;
			}

			auto bounces = find_users(function, (*inverse)->result);
			std::erase_if(bounces, [](const instruction* user) { return user->operation != "fmul"; });
			if (bounces.size() != 3 && bounces.size() != 6)
			{
				return;
			}

			if (ambient.specular_only || !ambient.unoccluded.empty())
			{
				throw std::runtime_error("the lighting shader has two ambient terms");
			}

			if (bounces.size() == 3)
			{
				ambient.specular_only = true;
				return;
			}

			ambient.unoccluded.emplace(entry.result, "%d" + screen->substr(1));
			ambient.unoccluded.emplace((*inverse)->result, "%v" + (*inverse)->result.substr(1));
			for (auto i = 0u; i < 3; i++) // 3 to 5 are specular
			{
				const auto product = find_bounce_product(function, *bounces[i]);
				if (!add_unoccluded_factor(function, ambient, product))
				{
					throw std::runtime_error("the lighting shader has no ambient occlusion");
				}

				ambient.unoccluded.erase(product);
				ambient.diffuse.emplace(product);
				ambient.diffuse.emplace(bounces[i]->result);
			}
		});

		return ambient;
	}

	std::vector<probe_gloss> find_probe_glosses(const function_text& function)
	{
		std::vector<probe_gloss> glosses;
		for_each_instruction(function, [&](const instruction& entry)
		{
			if (entry.operation != "fmul" || !entry.body.contains("0x400187C840000000")) // distance based roughness
			{
				return;
			}

			const auto& instructions = function.blocks[entry.block].instructions;
			const auto sharpened = std::ranges::find_if(instructions.rbegin(), instructions.rend(), [](const instruction& candidate)
			{
				return candidate.is_call("unary.f32") && candidate.argument(0) == "7";
			});

			const auto duplicate = std::ranges::any_of(glosses, [&](const probe_gloss& existing)
			{
				return existing.sharpened->block == entry.block;
			});

			if (duplicate || sharpened == instructions.rend() || entry.operands.size() != 1)
			{
				throw std::runtime_error("the lighting shader has an unknown probe gloss");
			}

			glosses.push_back(probe_gloss{&*sharpened, entry.operands.front()});
		});

		return glosses;
	}

	std::optional<probe_gloss> find_probe_gloss(const function_text& function)
	{
		const auto glosses = find_probe_glosses(function);
		if (glosses.size() > 1)
		{
			throw std::runtime_error("the lighting shader has an unknown probe gloss");
		}

		return glosses.empty() ? std::nullopt : std::optional(glosses.front());
	}

	const probe_gloss* find_probe_gloss_at(const std::vector<probe_gloss>& glosses, const instruction& entry)
	{
		const auto it = std::ranges::find(glosses, &entry, &probe_gloss::sharpened);
		return it != glosses.end() ? &*it : nullptr;
	}

	std::string write_probe_gloss(const probe_gloss& gloss, const std::function<std::string(const std::string&)>& replace)
	{
		return std::format("  %d{} = {}\n", gloss.sharpened->result.substr(1),
			replace_values(gloss.sharpened->body, [&](const std::string&) { return replace(gloss.source); }));
	}

	decal_mask_term find_decal_mask_term(const function_text& function)
	{
		decal_mask_term term{};
		auto squared = 0u;
		for_each_instruction(function, [&](const instruction& entry)
		{
			if (!entry.is_call("unary.f32") || entry.argument(0) != "7")
			{
				return;
			}

			const auto mask = find_scaled_sample(function, entry);
			for (const auto* product : find_users(function, entry.result))
			{
				if (mask.empty() || product->operation != "fmul" || !has_optional_factor(function, *product))
				{
					continue;
				}

				term.products.emplace(product->result, mask);
				squared += std::ranges::any_of(find_users(function, product->result), [&](const instruction* user)
				{
					return user->operation == "fmul" && std::ranges::find(user->operands, mask) != user->operands.end();
				});
			}
		});

		if (squared && squared != term.products.size())
		{
			throw std::runtime_error("the decal masks of the shader differ");
		}

		term.squared = squared != 0;
		return term;
	}

	std::string write_ambient_instruction(const ambient_term& ambient, const instruction& entry, const std::function<std::string(const std::string&)>& replace)
	{
		const auto replace_factor = [&](const std::string& value)
		{
			const auto factor = ambient.unoccluded.find(value);
			return factor == ambient.unoccluded.end() ? replace(value) : factor->second;
		};

		if (ambient.diffuse.contains(entry.result))
		{
			return std::format("  %d{} = {}\n", entry.result.substr(1), replace_values(entry.body, replace_factor));
		}

		const auto text = std::format("  %d{} = {}\n", entry.result.substr(1), replace_values(entry.body, replace));
		return entry.operation == "fmul" || entry.operation == "fsub"
			? text + std::format("  {} = {}\n", ambient.unoccluded.at(entry.result), replace_values(entry.body, replace_factor)) : text;
	}

	bool is_normal_length(const function_text& function, const instruction& entry)
	{
		constexpr std::string_view normal_scale = "0x3FE3333340000000";
		if (!entry.is_call("dot2.f32") || entry.argument(1) != entry.argument(3) || entry.argument(2) != entry.argument(4))
		{
			return false;
		}

		return std::ranges::any_of(find_users(function, entry.result), [&](const instruction* user)
		{
			return user->body.contains(normal_scale) || (user->operation == "fsub"
				&& std::ranges::any_of(find_users(function, user->result), [&](const instruction* next) { return next->body.contains(normal_scale); }));
		});
	}

	std::size_t find_decal_mask_block(const function_text& function)
	{
		for (const auto& block : function.blocks)
		{
			for (const auto& entry : block.instructions)
			{
				if (entry.operation == "and" && entry.argument(1) == "1023")
				{
					return entry.block;
				}
			}
		}

		for (std::size_t i = 0; i < function.blocks.size(); i++)
		{
			const auto& branch = function.blocks[i].instructions.back();
			const auto* condition = branch.targets.size() == 2 && !branch.operands.empty() ? function.find(branch.operands.front()) : nullptr;
			if (condition && condition->operation == "icmp" && condition->argument(1) == "65535")
			{
				return i;
			}
		}

		throw std::runtime_error("dxil: the lighting shader has no decal loop");
	}

	std::vector<std::string> read_surface_values(const function_text& function, const std::size_t mask_block)
	{
		const auto& block = function.blocks[mask_block];
		for (const auto successor : block.successors)
		{
			if (successor == mask_block + 1)
			{
				continue;
			}

			std::vector<std::string> values;
			for (const auto& entry : function.blocks[successor].instructions)
			{
				const auto input = std::ranges::find(entry.inputs, block.name, &phi_input::block);
				if (input != entry.inputs.end())
				{
					values.emplace_back(input->value);
				}
			}

			return values;
		}

		return {};
	}

	std::string find_coverage(const function_text& function, const std::size_t mask_block)
	{
		std::string coverage;
		for_each_instruction(function, [&](const instruction& entry)
		{
			const auto has_value = [&](const std::string_view value)
			{
				return std::ranges::contains(entry.inputs, value, &phi_input::value);
			};

			const auto constant = std::ranges::all_of(entry.inputs, [](const phi_input& input) { return input.value == zero || input.value == one; });
			if (entry.block > mask_block || !constant || !has_value(zero) || !has_value(one))
			{
				return;
			}

			if (!coverage.empty())
			{
				throw std::runtime_error("dxil: the lighting shader has more than one surface coverage");
			}

			coverage = entry.result;
		});

		return coverage;
	}
}
