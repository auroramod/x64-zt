#pragma once

#include <xsk/gsc/common/ast.hpp>

namespace zonetool::script_tree
{
	template <typename F>
	void visit(xsk::gsc::expr::ptr& value, const F& callback);

	template <typename F>
	void visit(xsk::gsc::expr_arguments::ptr& arguments, const F& callback)
	{
		for (auto& argument : arguments->list)
		{
			visit(argument, callback);
		}
	}

	template <typename F>
	void visit(xsk::gsc::call::ptr& value, const F& callback)
	{
		if (value->is<xsk::gsc::expr_function>())
		{
			visit(value->as<xsk::gsc::expr_function>().args, callback);
			return;
		}

		auto& pointer = value->as<xsk::gsc::expr_pointer>();
		visit(pointer.func, callback);
		visit(pointer.args, callback);
	}

	template <typename F>
	void visit(xsk::gsc::expr::ptr& value, const F& callback)
	{
		if (!value)
		{
			return;
		}

		switch (value->kind())
		{
		case xsk::gsc::node::expr_vector:
		{
			auto& vector = value->as<xsk::gsc::expr_vector>();
			visit(vector.x, callback);
			visit(vector.y, callback);
			visit(vector.z, callback);
			break;
		}
		case xsk::gsc::node::expr_paren:
			visit(value->as<xsk::gsc::expr_paren>().value, callback);
			break;
		case xsk::gsc::node::expr_size:
			visit(value->as<xsk::gsc::expr_size>().obj, callback);
			break;
		case xsk::gsc::node::expr_field:
			visit(value->as<xsk::gsc::expr_field>().obj, callback);
			break;
		case xsk::gsc::node::expr_array:
			visit(value->as<xsk::gsc::expr_array>().obj, callback);
			visit(value->as<xsk::gsc::expr_array>().key, callback);
			break;
		case xsk::gsc::node::expr_tuple:
			for (auto& entry : value->as<xsk::gsc::expr_tuple>().list)
			{
				visit(entry, callback);
			}
			break;
		case xsk::gsc::node::expr_istrue:
			visit(value->as<xsk::gsc::expr_istrue>().value, callback);
			break;
		case xsk::gsc::node::expr_isdefined:
			visit(value->as<xsk::gsc::expr_isdefined>().value, callback);
			break;
		case xsk::gsc::node::expr_add_array:
			visit(value->as<xsk::gsc::expr_add_array>().args, callback);
			break;
		case xsk::gsc::node::expr_method:
			visit(value->as<xsk::gsc::expr_method>().obj, callback);
			visit(value->as<xsk::gsc::expr_method>().value, callback);
			break;
		case xsk::gsc::node::expr_call:
			visit(value->as<xsk::gsc::expr_call>().value, callback);
			break;
		case xsk::gsc::node::expr_complement:
			visit(value->as<xsk::gsc::expr_complement>().rvalue, callback);
			break;
		case xsk::gsc::node::expr_negate:
			visit(value->as<xsk::gsc::expr_negate>().rvalue, callback);
			break;
		case xsk::gsc::node::expr_not:
			visit(value->as<xsk::gsc::expr_not>().rvalue, callback);
			break;
		case xsk::gsc::node::expr_binary:
			visit(value->as<xsk::gsc::expr_binary>().lvalue, callback);
			visit(value->as<xsk::gsc::expr_binary>().rvalue, callback);
			break;
		case xsk::gsc::node::expr_ternary:
			visit(value->as<xsk::gsc::expr_ternary>().test, callback);
			visit(value->as<xsk::gsc::expr_ternary>().true_expr, callback);
			visit(value->as<xsk::gsc::expr_ternary>().false_expr, callback);
			break;
		case xsk::gsc::node::expr_assign:
			visit(value->as<xsk::gsc::expr_assign>().lvalue, callback);
			visit(value->as<xsk::gsc::expr_assign>().rvalue, callback);
			break;
		case xsk::gsc::node::expr_increment:
			visit(value->as<xsk::gsc::expr_increment>().lvalue, callback);
			break;
		case xsk::gsc::node::expr_decrement:
			visit(value->as<xsk::gsc::expr_decrement>().lvalue, callback);
			break;
		default:
			break;
		}

		callback(value);
	}

	template <typename F>
	void visit_expressions(xsk::gsc::stmt& statement, const F& callback)
	{
		const auto visit_event = [&](auto& event)
		{
			visit(event.obj, callback);
			visit(event.event, callback);
			visit(event.args, callback);
		};

		switch (statement.kind())
		{
		case xsk::gsc::node::stmt_expr:
			visit(statement.as<xsk::gsc::stmt_expr>().value, callback);
			break;
		case xsk::gsc::node::stmt_endon:
			visit(statement.as<xsk::gsc::stmt_endon>().obj, callback);
			visit(statement.as<xsk::gsc::stmt_endon>().event, callback);
			break;
		case xsk::gsc::node::stmt_notify:
			visit_event(statement.as<xsk::gsc::stmt_notify>());
			break;
		case xsk::gsc::node::stmt_waittill:
			visit_event(statement.as<xsk::gsc::stmt_waittill>());
			break;
		case xsk::gsc::node::stmt_waittillmatch:
			visit_event(statement.as<xsk::gsc::stmt_waittillmatch>());
			break;
		case xsk::gsc::node::stmt_wait:
			visit(statement.as<xsk::gsc::stmt_wait>().time, callback);
			break;
		case xsk::gsc::node::stmt_if:
			visit(statement.as<xsk::gsc::stmt_if>().test, callback);
			break;
		case xsk::gsc::node::stmt_ifelse:
			visit(statement.as<xsk::gsc::stmt_ifelse>().test, callback);
			break;
		case xsk::gsc::node::stmt_while:
			visit(statement.as<xsk::gsc::stmt_while>().test, callback);
			break;
		case xsk::gsc::node::stmt_dowhile:
			visit(statement.as<xsk::gsc::stmt_dowhile>().test, callback);
			break;
		case xsk::gsc::node::stmt_for:
			visit(statement.as<xsk::gsc::stmt_for>().test, callback);
			break;
		case xsk::gsc::node::stmt_foreach:
			visit(statement.as<xsk::gsc::stmt_foreach>().container, callback);
			visit(statement.as<xsk::gsc::stmt_foreach>().value, callback);
			visit(statement.as<xsk::gsc::stmt_foreach>().index, callback);
			visit(statement.as<xsk::gsc::stmt_foreach>().key, callback);
			break;
		case xsk::gsc::node::stmt_switch:
			visit(statement.as<xsk::gsc::stmt_switch>().test, callback);
			break;
		case xsk::gsc::node::stmt_case:
			visit(statement.as<xsk::gsc::stmt_case>().value, callback);
			break;
		case xsk::gsc::node::stmt_return:
			visit(statement.as<xsk::gsc::stmt_return>().value, callback);
			break;
		default:
			break;
		}
	}

	template <typename F>
	void visit_statements(xsk::gsc::stmt_list& list, const F& callback);

	template <typename F>
	void visit_statement(xsk::gsc::stmt::ptr& slot, const F& callback)
	{
		if (!slot)
		{
			return;
		}

		if (!callback(slot))
		{
			return;
		}

		const auto location = slot->loc();
		const auto visit_header = [&](xsk::gsc::stmt::ptr& part)
		{
			visit_statement(part, callback);
			if (!part)
			{
				part = xsk::gsc::stmt_empty::make(location);
			}
		};

		const auto visit_body = [&](xsk::gsc::stmt::ptr& body)
		{
			visit_statement(body, callback);
			if (!body)
			{
				body = xsk::gsc::stmt_comp::make(location, xsk::gsc::stmt_list::make(location));
			}
		};

		switch (slot->kind())
		{
		case xsk::gsc::node::stmt_list:
			visit_statements(slot->as<xsk::gsc::stmt_list>(), callback);
			break;
		case xsk::gsc::node::stmt_comp:
			visit_statements(*slot->as<xsk::gsc::stmt_comp>().block, callback);
			break;
		case xsk::gsc::node::stmt_if:
			visit_body(slot->as<xsk::gsc::stmt_if>().body);
			break;
		case xsk::gsc::node::stmt_ifelse:
			visit_body(slot->as<xsk::gsc::stmt_ifelse>().stmt_if);
			visit_body(slot->as<xsk::gsc::stmt_ifelse>().stmt_else);
			break;
		case xsk::gsc::node::stmt_while:
			visit_body(slot->as<xsk::gsc::stmt_while>().body);
			break;
		case xsk::gsc::node::stmt_dowhile:
			visit_body(slot->as<xsk::gsc::stmt_dowhile>().body);
			break;
		case xsk::gsc::node::stmt_for:
			visit_header(slot->as<xsk::gsc::stmt_for>().init);
			visit_header(slot->as<xsk::gsc::stmt_for>().iter);
			visit_body(slot->as<xsk::gsc::stmt_for>().body);
			break;
		case xsk::gsc::node::stmt_foreach:
			visit_body(slot->as<xsk::gsc::stmt_foreach>().body);
			break;
		case xsk::gsc::node::stmt_switch:
			visit_statements(*slot->as<xsk::gsc::stmt_switch>().body->block, callback);
			break;
		case xsk::gsc::node::stmt_case:
			visit_statements(*slot->as<xsk::gsc::stmt_case>().body, callback);
			break;
		case xsk::gsc::node::stmt_default:
			visit_statements(*slot->as<xsk::gsc::stmt_default>().body, callback);
			break;
		default:
			break;
		}
	}

	template <typename F>
	void visit_statements(xsk::gsc::stmt_list& list, const F& callback)
	{
		for (auto& statement : list.list)
		{
			visit_statement(statement, callback);
		}

		std::erase_if(list.list, [](const auto& statement) { return !statement; });
	}

	inline const std::string* literal_argument(xsk::gsc::call& value, const std::size_t index)
	{
		if (!value.is<xsk::gsc::expr_function>())
		{
			return nullptr;
		}

		const auto& arguments = value.as<xsk::gsc::expr_function>().args->list;
		return index < arguments.size() && arguments[index]->is<xsk::gsc::expr_string>() ? &arguments[index]->as<xsk::gsc::expr_string>().value : nullptr;
	}

	inline bool calls(xsk::gsc::call& value, const std::string_view name)
	{
		return value.is<xsk::gsc::expr_function>() && value.as<xsk::gsc::expr_function>().path->value.empty() && value.as<xsk::gsc::expr_function>().name->value == name;
	}
}
