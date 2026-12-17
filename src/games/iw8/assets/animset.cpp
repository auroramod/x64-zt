#include <std_include.hpp>
#include "animset.hpp"

namespace zonetool::iw8
{
	namespace
	{
		template <typename Walk>
		void walk_anims(Walk walk, AnimsetAnim*& field, const unsigned int count)
		{
			if (const auto anims = walk.array(field, count, 7))
			{
				for (auto i = 0u; i < count; i++)
				{
					walk.script_string(anims[i].name);
					walk.script_string(anims[i].aimsetName);
				}
			}
		}

		template <typename Walk>
		void walk_params(Walk walk, ASM_Function_Param*& field, const int count)
		{
			if (const auto params = walk.array(field, count, 3))
			{
				for (auto i = 0; i < count; i++)
				{
					if (params[i].m_Type == ParamType_String)
					{
						walk.script_string(params[i].u.m_String);
					}
				}
			}
		}

		template <typename Walk>
		void walk_function(Walk walk, ASM_Function& func)
		{
			walk_params(walk, func.m_Params, func.m_NumParams);
		}

		template <typename Walk>
		void walk_functions(Walk walk, ASM_Function*& field, const unsigned int count)
		{
			if (const auto funcs = walk.array(field, count, 7))
			{
				for (auto i = 0u; i < count; i++)
				{
					walk_function(walk, funcs[i]);
				}
			}
		}

		template <typename Walk>
		void walk_asm_state(Walk walk, ASM_State& state, const ASM_Mode mode)
		{
			if (const auto transitions = walk.array(state.m_Transitions, state.m_NumTransitions, 7))
			{
				for (auto i = 0; i < state.m_NumTransitions; i++)
				{
					walk_function(walk, transitions[i].m_FuncName);
				}
			}

			walk.script_string(state.m_Name);
			walk.script_strings(state.m_Subtrees, state.m_NumSubtrees);
			walk_function(walk, state.m_PlayAnim);
			walk_function(walk, state.m_PlayAnimNoteHandler);
			walk_function(walk, state.m_ChooseAnimFunc);
			walk_function(walk, state.m_TerminateFunc);
			walk.script_string(state.m_ExitNotify);
			walk.script_string(state.m_FacialState);
			walk_params(walk, state.m_DeathParams, state.m_DeathNumParams);
			walk_params(walk, state.m_PainParams, state.m_PainNumParams);
			walk_params(walk, state.m_ExecutionParams, state.m_ExecutionNumParams);

			if (mode == ASM_MODE_PLAYER)
			{
				if (const auto player_state = walk.array(state.u.m_PlayerState, 1, 7))
				{
					walk_function(walk, player_state->m_UpdateFunc);
					walk_params(walk, player_state->m_ScriptedAnimParams, player_state->m_ScriptedAnimNumParams);
				}
			}
			else if (mode == ASM_MODE_AI)
			{
				if (const auto ai_state = walk.array(state.u.m_AIState, 1, 7))
				{
					walk_params(walk, ai_state->m_PowerDownParams, ai_state->m_PowerDownNumParams);
					walk.script_string(ai_state->m_AnimMode);
					walk.script_string(ai_state->m_OrientMode);
					walk.script_string(ai_state->m_AnimModeMP);
					walk.script_string(ai_state->m_OrientModeMP);
				}
			}
		}

		template <typename Walk>
		void walk_player_alias(Walk walk, PlayerAnimsetAlias& alias)
		{
			walk.script_string(alias.aimState);
			walk.script_string(alias.aimAlias);
			walk.script_string(alias.moveTurnState);
			walk.script_string(alias.moveTurnAlias);

			if (const auto addons = walk.array(alias.aliasAddons, alias.numAliasAddons, 3))
			{
				for (auto i = 0u; i < alias.numAliasAddons; i++)
				{
					walk.script_string(addons[i].stateName);
					walk.script_string(addons[i].aliasName);
					walk.script_string(addons[i].addonType);
				}
			}

			walk.script_strings(alias.patchInfo.strings, alias.patchInfo.numStrings);
		}

		template <typename Walk>
		void walk_alias(Walk walk, AnimsetAlias& alias, const ASM_Mode mode)
		{
			walk.script_string(alias.name);
			walk_anims(walk, alias.anims, alias.numAnims);
			walk_functions(walk, alias.funcs, alias.numFuncs);
			walk.script_strings(alias.addons, alias.numAddons);
			walk.script_string(alias.animAlias);
			walk.script_string(alias.curveName);

			if (mode == ASM_MODE_AI)
			{
				if (const auto ai_alias = walk.array(alias.u.m_AIAnimsetAlias, 1, 7))
				{
					walk_anims(walk, ai_alias->redAnims, ai_alias->numRedAnims);
				}
			}
			else if (mode == ASM_MODE_PLAYER)
			{
				if (const auto player_alias = walk.array(alias.u.m_PlayerAnimsetAlias, 1, 7))
				{
					walk_player_alias(walk, *player_alias);
				}
			}
		}

		template <typename Walk>
		void walk_player_state(Walk walk, PlayerAnimsetState& state)
		{
			if (const auto types = walk.array(state.aliasesPerConditionType, state.numConditionTypes, 7))
			{
				for (auto i = 0u; i < state.numConditionTypes; i++)
				{
					if (const auto aliases = walk.array(types[i].aliases, types[i].numConditionValues, 7))
					{
						for (auto j = 0u; j < types[i].numConditionValues; j++)
						{
							walk.array(aliases[j].array, aliases[j].wordCount, 3);
						}
					}
				}
			}
		}

		template <typename Walk>
		void walk_state(Walk walk, AnimsetState& state, const ASM_Mode mode)
		{
			walk.script_string(state.name);

			if (const auto aliases = walk.array(state.animAliases, state.numAnimAliases, 7))
			{
				for (auto i = 0u; i < state.numAnimAliases; i++)
				{
					walk_alias(walk, aliases[i], mode);
				}
			}

			if (const auto aliases = walk.array(state.blendtreeAliases, state.numBlendtreeAliases, 7))
			{
				for (auto i = 0u; i < state.numBlendtreeAliases; i++)
				{
					walk.script_string(aliases[i].name);
					walk.script_string(aliases[i].graftNode);
					walk.script_string(aliases[i].blendtreeName);
					walk_functions(walk, aliases[i].funcs, aliases[i].numFuncs);
				}
			}

			walk.script_string(state.notify);
			walk.script_string(state.aimsetTarget);
			walk.script_string(state.aimsetRoot);
			walk.array(state.animEntryMap, state.numAnims, 1);

			if (mode == ASM_MODE_AI)
			{
				walk.array(state.u.m_AIAnimsetState, 1, 0);
			}
			else if (mode == ASM_MODE_PLAYER)
			{
				if (const auto player_state = walk.array(state.u.m_PlayerAnimsetState, 1, 7))
				{
					walk_player_state(walk, *player_state);
				}
			}
		}

		template <typename Walk>
		void walk_animset(Walk walk, Animset& asset)
		{
			walk.script_string(asset.constName);
			walk.script_string(asset.animTree);

			if (const auto states = walk.array(asset.states, asset.numStates, 7))
			{
				for (auto i = 0u; i < asset.numStates; i++)
				{
					walk_state(walk, states[i], asset.mode);
				}
			}

			walk.script_string(asset.startStateName);
			walk.script_string(asset.startAliasName);
			walk.script_string(asset.clearStateName);
			walk.script_string(asset.clearAliasName);
			walk.script_string(asset.alwaysOnStateName);

			if (asset.mode == ASM_MODE_AI)
			{
				walk.array(asset.u.m_AIAnimset, 1, 3);
			}
			else if (asset.mode == ASM_MODE_PLAYER)
			{
				if (const auto player = walk.array(asset.u.m_PlayerAnimset, 1, 7))
				{
					walk.array(player->packMap, player->numPackMapEntries, 1);
					walk.array(player->unpackMap, player->numUnpackMapEntries, 1);
					walk.script_string(player->patchName);
				}
			}
		}

		template <typename Walk>
		void walk_asm(Walk walk, ASM& asset)
		{
			walk.script_string(asset.m_Name);

			if (const auto states = walk.array(asset.m_States, asset.m_NumStates, 7))
			{
				for (auto i = 0; i < asset.m_NumStates; i++)
				{
					walk_asm_state(walk, states[i], asset.m_Mode);
				}
			}

			if (const auto groups = walk.array(asset.m_LogicGroups, asset.m_NumLogicGroups, 7))
			{
				for (auto i = 0; i < asset.m_NumLogicGroups; i++)
				{
					walk_function(walk, groups[i].m_InitFunc);
					walk_function(walk, groups[i].m_TerminateFunc);
				}
			}

			walk.array(asset.m_FuncIDs, asset.m_NumFuncIDs, 3);

			if (asset.m_Mode == ASM_MODE_AI)
			{
				if (const auto ai = walk.array(asset.u.m_AIASM, 1, 7))
				{
					walk.array(ai->m_Services, ai->m_NumServices, 3);
				}
			}
			else if (asset.m_Mode == ASM_MODE_PLAYER)
			{
				walk.array(asset.u.m_PlayerASM, 1, 0);
			}
		}

		void read_function_164(zone_reader& reader, ASM_Function_164& func)
		{
			walk_params(read_walk{reader}, func.m_Params, func.m_NumParams);
		}

		void read_functions_164(zone_reader& reader, ASM_Function_164*& field, const unsigned int count)
		{
			if (const auto funcs = reader.read_array(field, 7, count))
			{
				for (auto i = 0u; i < count; i++)
				{
					read_function_164(reader, funcs[i]);
				}
			}
		}

		void read_asm_state_164(zone_reader& reader, ASM_State_164& state, const ASM_Mode mode)
		{
			if (const auto transitions = reader.read_array(state.m_Transitions, 7, state.m_NumTransitions))
			{
				for (auto i = 0; i < state.m_NumTransitions; i++)
				{
					read_function_164(reader, transitions[i].m_FuncName);
				}
			}

			reader.read_script_string(state.m_Name);
			reader.read_script_string_array(state.m_Subtrees, state.m_NumSubtrees);
			read_function_164(reader, state.m_PlayAnim);
			read_function_164(reader, state.m_PlayAnimNoteHandler);
			read_function_164(reader, state.m_ChooseAnimFunc);
			read_function_164(reader, state.m_TerminateFunc);
			reader.read_script_string(state.m_ExitNotify);
			reader.read_script_string(state.m_FacialState);
			walk_params(read_walk{reader}, state.m_DeathParams, state.m_DeathNumParams);
			walk_params(read_walk{reader}, state.m_PainParams, state.m_PainNumParams);
			walk_params(read_walk{reader}, state.m_ExecutionParams, state.m_ExecutionNumParams);

			if (mode == ASM_MODE_AI)
			{
				if (const auto ai_state = reader.read_single(state.u.m_AIState, 7))
				{
					walk_params(read_walk{reader}, ai_state->m_PowerDownParams, ai_state->m_PowerDownNumParams);
					reader.read_script_string(ai_state->m_AnimMode);
					reader.read_script_string(ai_state->m_OrientMode);
					reader.read_script_string(ai_state->m_AnimModeMP);
					reader.read_script_string(ai_state->m_OrientModeMP);
				}
			}
			else if (mode == ASM_MODE_PLAYER)
			{
				if (const auto player_state = reader.read_single(state.u.m_PlayerState, 7))
				{
					read_function_164(reader, player_state->m_UpdateFunc);
					walk_params(read_walk{reader}, player_state->m_ScriptedAnimParams, player_state->m_ScriptedAnimNumParams);
				}
			}
		}

		void read_player_alias_164(zone_reader& reader, PlayerAnimsetAlias_164* alias)
		{
			reader.read_script_string(alias->aimState);
			reader.read_script_string(alias->aimAlias);
			reader.read_script_string(alias->moveTurnState);
			reader.read_script_string(alias->moveTurnAlias);

			if (const auto addons = reader.read_array(alias->aliasAddons, 3, alias->numAliasAddons))
			{
				for (auto i = 0u; i < alias->numAliasAddons; i++)
				{
					reader.read_script_string(addons[i].stateName);
					reader.read_script_string(addons[i].aliasName);
					reader.read_script_string(addons[i].addonType);
				}
			}

			reader.read_script_string_array(alias->patchInfo.strings, alias->patchInfo.numStrings);
		}

		void read_alias_164(zone_reader& reader, AnimsetAlias_164& alias, const ASM_Mode mode)
		{
			reader.read_script_string(alias.name);
			reader.read_script_string(alias.animAlias);
			walk_anims(read_walk{reader}, alias.anims, alias.numAnims);
			read_functions_164(reader, alias.funcs, alias.numFuncs);
			reader.read_script_string_array(alias.addons, alias.numAddons);
			reader.read_script_string(alias.curveName);

			if (mode == ASM_MODE_AI)
			{
				if (const auto ai_alias = reader.read_single(alias.u.m_AIAnimsetAlias, 7))
				{
					walk_anims(read_walk{reader}, ai_alias->redAnims, ai_alias->numRedAnims);
				}
			}
			else if (mode == ASM_MODE_PLAYER)
			{
				if (const auto player_alias = reader.read_single(alias.u.m_PlayerAnimsetAlias, 7))
				{
					read_player_alias_164(reader, player_alias);
				}
			}
		}

		void read_player_state_164(zone_reader& reader, PlayerAnimsetState_164* state)
		{
			const auto types = reader.read_array(state->aliasesPerConditionType, 7, state->numConditionTypes);
			if (!types)
			{
				return;
			}

			for (auto i = 0u; i < state->numConditionTypes; i++)
			{
				if (const auto aliases = reader.read_array(types[i].aliases, 7, types[i].numConditionValues))
				{
					for (auto j = 0u; j < types[i].numConditionValues; j++)
					{
						reader.read_array(aliases[j].array, 3, aliases[j].wordCount);
					}
				}
			}
		}

		void read_state_164(zone_reader& reader, AnimsetState_164& state, const ASM_Mode mode)
		{
			reader.read_script_string(state.name);
			reader.read_script_string(state.notify);
			reader.read_script_string(state.aimsetTarget);
			reader.read_script_string(state.aimsetRoot);

			if (const auto aliases = reader.read_array(state.animAliases, 7, state.numAnimAliases))
			{
				for (auto i = 0u; i < state.numAnimAliases; i++)
				{
					read_alias_164(reader, aliases[i], mode);
				}
			}

			if (const auto aliases = reader.read_array(state.blendtreeAliases, 7, state.numBlendtreeAliases))
			{
				for (auto i = 0u; i < state.numBlendtreeAliases; i++)
				{
					reader.read_script_string(aliases[i].name);
					reader.read_script_string(aliases[i].graftNode);
					reader.read_script_string(aliases[i].blendtreeName);
					read_functions_164(reader, aliases[i].funcs, aliases[i].numFuncs);
					reader.push_stream(XFILE_BLOCK_RUNTIME);
					reader.read_stream(aliases[i].runtime18, 7, 8, 1);
					reader.pop_stream();
					reader.push_stream(XFILE_BLOCK_RUNTIME);
					reader.read_stream(aliases[i].runtime20, 7, 8, 1);
					reader.pop_stream();
				}
			}

			reader.push_stream(XFILE_BLOCK_RUNTIME);
			reader.read_stream(state.runtime30, 7, 8, 1);
			reader.pop_stream();

			reader.read_array(state.animEntryMap, 1, state.numAnims);

			if (mode == ASM_MODE_AI)
			{
				reader.read_array(state.u.m_AIAnimsetState, 0, 1);
			}
			else if (mode == ASM_MODE_PLAYER)
			{
				if (const auto player_state = reader.read_single(state.u.m_PlayerAnimsetState, 7))
				{
					read_player_state_164(reader, player_state);
				}
			}
		}
	}

	void animset::read(zone_reader& reader, Animset* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);

		if (is_loading_164())
		{
			reader.read_script_string(asset->constName);
			reader.read_script_string(asset->animTree);

			auto* raw_states = reinterpret_cast<AnimsetState_164*>(asset->states);
			if (reader.read_array(raw_states, 7, asset->numStates))
			{
				for (auto i = 0u; i < asset->numStates; i++)
				{
					read_state_164(reader, raw_states[i], asset->mode);
				}
			}
			asset->states = nullptr;
			asset->numStates = 0;
			ZONETOOL_WARNING("1.67 aianimset \"%s\" has no 1.20 state conversion, its states are dropped", asset->name);

			reader.read_script_string(asset->startStateName);
			reader.read_script_string(asset->startAliasName);
			reader.read_script_string(asset->clearStateName);
			reader.read_script_string(asset->clearAliasName);
			reader.read_script_string(asset->alwaysOnStateName);

			if (asset->mode == ASM_MODE_AI)
			{
				reader.read_stream(asset->u.m_AIAnimset, 3, 0x60, 1);
			}
			else if (asset->mode == ASM_MODE_PLAYER)
			{
				auto* player = reinterpret_cast<PlayerAnimset_164*>(asset->u.m_PlayerAnimset);
				if (reader.read_single(player, 7))
				{
					reader.read_array(player->packMap, 1, player->numPackMapEntries);
					reader.read_array(player->unpackMap, 1, player->numUnpackMapEntries);
					reader.read_script_string(player->patchName);
				}
				asset->u.m_PlayerAnimset = nullptr;
			}
			reader.pop_stream();
			return;
		}

		walk_animset(read_walk{reader}, *asset);
		reader.pop_stream();
	}

	void ai_asm::read(zone_reader& reader, ASM* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->m_szName);

		if (is_loading_164())
		{
			reader.read_script_string(asset->m_Name);

			auto* raw_states = reinterpret_cast<ASM_State_164*>(asset->m_States);
			if (reader.read_array(raw_states, 7, asset->m_NumStates))
			{
				for (auto i = 0; i < asset->m_NumStates; i++)
				{
					read_asm_state_164(reader, raw_states[i], asset->m_Mode);
				}
			}
			asset->m_States = nullptr;
			asset->m_NumStates = 0;
			ZONETOOL_WARNING("1.67 aiasm \"%s\" has no 1.20 state conversion, its states and logic groups are dropped", asset->m_szName);

			auto* raw_groups = reinterpret_cast<ASM_LogicGroup_164*>(asset->m_LogicGroups);
			if (reader.read_array(raw_groups, 7, asset->m_NumLogicGroups))
			{
				for (auto i = 0; i < asset->m_NumLogicGroups; i++)
				{
					read_function_164(reader, raw_groups[i].m_InitFunc);
					read_function_164(reader, raw_groups[i].m_TerminateFunc);
				}
			}
			asset->m_LogicGroups = nullptr;
			asset->m_NumLogicGroups = 0;

			reader.push_stream(XFILE_BLOCK_RUNTIME);
			reader.read_array(asset->m_FuncIDs, 3, asset->m_NumFuncIDs);
			reader.pop_stream();

			if (asset->m_Mode == ASM_MODE_AI)
			{
				auto* extra = reinterpret_cast<ASM_AIExtra_164*>(asset->u.m_AIASM);
				asset->u.m_AIASM = nullptr;
				if (reader.read_single(extra, 7))
				{
					reader.read_array(extra->data0, 3, extra->count8);
					reader.push_stream(XFILE_BLOCK_RUNTIME);
					reader.read_single(extra->runtime10, 3);
					reader.pop_stream();

					auto* ai = reader.allocate<AI_ASM>();
					ai->m_Services = extra->data0;
					ai->m_NumServices = extra->count8;
					ai->m_ScriptHandler = 0;
					asset->u.m_AIASM = ai;
				}
			}
			else if (asset->m_Mode == ASM_MODE_PLAYER)
			{
				reader.read_stream(asset->u.m_PlayerASM, 0, 1, 1);
			}
			reader.pop_stream();
			return;
		}

		walk_asm(read_walk{reader}, *asset);
		reader.pop_stream();
	}

	void animset::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		walk_animset(write_walk{zone, buf}, *dest);
		buf->pop_stream();
	}

	void animset::dump(Animset* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("aianimset\\"s + asset->name + ".aianimsetb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);
		walk_animset(dump_walk{dump}, *asset);
		dump.close();
	}

	Animset* animset::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("aianimset\\"s + name + ".aianimsetb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing aianimset \"%s\"...", name.data());

		auto* asset = read.read_single<Animset>();
		asset->name = read.read_string();
		walk_animset(parse_script_walk{{read}, this->script_strings_}, *asset);
		read.close();
		return asset;
	}

	void animset::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<Animset>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void animset::prepare(zone_buffer* buf, zone_memory*)
	{
		if (!this->referenced())
		{
			walk_animset(prepare_walk{buf, this->script_strings_}, *this->asset_);
		}
	}

	std::string animset::name()
	{
		return this->name_;
	}

	std::int32_t animset::type()
	{
		return ASSET_TYPE_AI_ANIM_SET;
	}

	void ai_asm::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->m_szName = buf->write_str(this->name());
		walk_asm(write_walk{zone, buf}, *dest);
		buf->pop_stream();
	}

	void ai_asm::dump(ASM* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("aiasm\\"s + asset->m_szName + ".aiasmb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->m_szName);
		walk_asm(dump_walk{dump}, *asset);
		dump.close();
	}

	ASM* ai_asm::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("aiasm\\"s + name + ".aiasmb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing aiasm \"%s\"...", name.data());

		auto* asset = read.read_single<ASM>();
		asset->m_szName = read.read_string();
		walk_asm(parse_script_walk{{read}, this->script_strings_}, *asset);
		read.close();
		return asset;
	}

	void ai_asm::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<ASM>();
			this->asset_->m_szName = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void ai_asm::prepare(zone_buffer* buf, zone_memory*)
	{
		if (!this->referenced())
		{
			walk_asm(prepare_walk{buf, this->script_strings_}, *this->asset_);
		}
	}

	std::string ai_asm::name()
	{
		return this->name_;
	}

	std::int32_t ai_asm::type()
	{
		return ASSET_TYPE_AI_ASM;
	}
}
