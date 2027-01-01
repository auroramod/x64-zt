#include <std_include.hpp>
#include "scriptable.hpp"

namespace zonetool::iw8
{
	namespace
	{
		template <typename Walk>
		void walk_events(Walk walk, ScriptableEventDef*& field, unsigned int count);

		template <typename Walk>
		void walk_tag(Walk walk, const char*& name, scr_string_t& scr_name)
		{
			walk.string(name);
			walk.script_string(scr_name);
		}

		template <typename Walk>
		void walk_model_event(Walk walk, ScriptableEventModelDef& event)
		{
			if (event.dataType == SCRIPTABLE_MODEL_DATA_COMPOSITE_MODEL)
			{
				walk.asset(ASSET_TYPE_XCOMPOSITEMODEL, event.data.compositeModel);
			}
			else if (event.dataType == SCRIPTABLE_MODEL_DATA_MODEL)
			{
				walk.asset(ASSET_TYPE_XMODEL, event.data.model);
			}
		}

		template <typename Walk>
		void walk_note_tracks(Walk walk, ScriptableEventNoteTrackDef& event)
		{
			if (const auto note_tracks = walk.array(event.noteTracks, event.noteTrackCount, 7))
			{
				for (auto i = 0u; i < event.noteTrackCount; i++)
				{
					walk_tag(walk, note_tracks[i].noteTrackName, note_tracks[i].scrNoteTrackName);
					walk_events(walk, note_tracks[i].events, note_tracks[i].numEvents);
				}
			}
		}

		template <typename Walk>
		void walk_compass_icon(Walk walk, ScriptableEventCompassIconDef& event)
		{
			for (auto material : {&event.friendlyArrow, &event.friendlyFiring, &event.friendlyChatting, &event.friendlyYelling,
				&event.partyArrow, &event.partyFiring, &event.partyChatting, &event.partyYelling, &event.squadArrow, &event.squadFiring})
			{
				walk.asset(ASSET_TYPE_MATERIAL, *material);
			}

			for (auto& material : event.enemyCompassIconQuiet)
			{
				walk.asset(ASSET_TYPE_MATERIAL, material);
			}

			for (auto& material : event.enemyCompassIconFiring)
			{
				walk.asset(ASSET_TYPE_MATERIAL, material);
			}

			walk.asset(ASSET_TYPE_MATERIAL, event.enemyCompassIconDirectional);
		}

		template <typename Walk>
		void walk_event_data(Walk walk, ScriptableEventDef& event)
		{
			auto& data = event.data;
			if (const auto base = walk.array(data.anonymous.base, 1, 7))
			{
				walk.string(base->name);
			}

			switch (event.type)
			{
			case Scriptable_EventType_Random:
				walk_events(walk, data.random.eventsA, data.random.eventACount);
				walk_events(walk, data.random.eventsB, data.random.eventBCount);
				break;
			case Scriptable_EventType_Script:
				walk_tag(walk, data.script.notification, data.script.scrNotification);
				break;
			case Scriptable_EventType_Model:
				walk_model_event(walk, data.model);
				break;
			case Scriptable_EventType_Collision:
				walk.string(data.collision.collmapName);
				walk.asset(ASSET_TYPE_XMODEL, data.collision.model);
				break;
			case Scriptable_EventType_Animation:
				walk.asset(ASSET_TYPE_XANIMPARTS, data.animation.animation);
				walk_events(walk, data.animation.eventsAtEnd, data.animation.eventAtEndCount);
				break;
			case Scriptable_EventType_HideShowBone:
				walk_tag(walk, data.hideShowBone.tagName, data.hideShowBone.scrTagName);
				break;
			case Scriptable_EventType_DisablePhysicsSubShape:
				walk.string(data.disablePhysicsSubShape.mutableShapeName);
				break;
			case Scriptable_EventType_NoteTrack:
				walk_note_tracks(walk, data.noteTrack);
				break;
			case Scriptable_EventType_SpawnDynent:
				walk.asset(ASSET_TYPE_XMODEL, data.spawnDynent.model);
				walk_tag(walk, data.spawnDynent.tagName, data.spawnDynent.scrTagName);
				walk.string(data.spawnDynent.effectAlias);
				walk.asset(ASSET_TYPE_VFX, data.spawnDynent.effectDef.particleSystemDef);
				break;
			case Scriptable_EventType_PFX:
				walk.script_strings(data.particleFX.scrTagNames, data.particleFX.scrTagCount);
				walk.script_strings(data.particleFX.scrEndTagNames, data.particleFX.scrEndTagCount);
				walk.string(data.particleFX.effectAlias);
				walk.asset(ASSET_TYPE_VFX, data.particleFX.effectDef.particleSystemDef);
				break;
			case Scriptable_EventType_Sound:
				walk_tag(walk, data.sound.tagName, data.sound.scrTagName);
				walk.string(data.sound.soundAlias);
				walk.string(data.sound.explosionReflClass);
				break;
			case Scriptable_EventType_Explosion:
				walk_tag(walk, data.explosion.tagName, data.explosion.scrTagName);
				walk.asset(ASSET_TYPE_WEAPON, data.explosion.weapon);
				break;
			case Scriptable_EventType_Rumble:
				walk_tag(walk, data.rumble.tagName, data.rumble.scrTagName);
				walk.string(data.rumble.rumble);
				walk.asset(ASSET_TYPE_RUMBLE, data.rumble.rumbleAsset);
				break;
			case Scriptable_EventType_Screenshake:
				walk_tag(walk, data.screenshake.tagName, data.screenshake.scrTagName);
				break;
			case Scriptable_EventType_SetMayhem:
				walk.asset(ASSET_TYPE_MAYHEM, data.setMayhem.mayhem);
				break;
			case Scriptable_EventType_ClientViewSelector:
				walk_events(walk, data.clientViewSelector.events1p, data.clientViewSelector.event1pCount);
				walk_events(walk, data.clientViewSelector.events3p, data.clientViewSelector.event3pCount);
				break;
			case Scriptable_EventType_TeamSelector:
				walk_events(walk, data.teamSelector.eventsPass, data.teamSelector.eventPassCount);
				walk_events(walk, data.teamSelector.eventsFail, data.teamSelector.eventFailCount);
				break;
			case Scriptable_EventType_AddModel:
				walk_tag(walk, data.addModel.tagName, data.addModel.scrTagName);
				walk.asset(ASSET_TYPE_XMODEL, data.addModel.model);
				break;
			case Scriptable_EventType_CompassIcon:
				walk_compass_icon(walk, data.compassIcon);
				break;
			case Scriptable_EventType_DynamicBoneNoiseCurve:
				walk.asset(ASSET_TYPE_XANIMCURVE, data.dynamicBoneNoiseCurve.curve);
				break;
			case Scriptable_EventType_Footstep:
				walk_tag(walk, data.footstep.tagName, data.footstep.scrTagName);
				walk.string(data.footstep.soundAlias);
				walk.asset(ASSET_TYPE_FOOTSTEP_VFX, data.footstep.rightFootstepVFX);
				walk.asset(ASSET_TYPE_FOOTSTEP_VFX, data.footstep.leftFootstepVFX);
				break;
			case Scriptable_EventType_GravityArc:
				walk_events(walk, data.gravityArc.eventsAtEnd, data.gravityArc.eventAtEndCount);
				break;
			case Scriptable_EventType_Objective:
				walk.string(data.objective.description);
				walk.string(data.objective.icon);
				walk.string(data.objective.label);
				walk.asset(ASSET_TYPE_IMAGE, data.objective.iconImage);
				break;
			default:
				break;
			}
		}

		template <typename Walk>
		void walk_events(Walk walk, ScriptableEventDef*& field, const unsigned int count)
		{
			if (const auto events = walk.array(field, count, 7))
			{
				for (auto i = 0u; i < count; i++)
				{
					walk.string(events[i].base.name);
					walk_event_data(walk, events[i]);
				}
			}
		}

		template <typename Walk>
		void walk_state_base(Walk walk, ScriptableStateBaseDef& base)
		{
			walk.string(base.name);
			walk_events(walk, base.events, base.numEvents);
		}

		template <typename Walk>
		void walk_state_data(Walk walk, ScriptableStateDef& state)
		{
			auto& data = state.data;
			if (const auto base = walk.array(data.simple.base, 1, 7))
			{
				walk_state_base(walk, *base);
			}

			switch (state.type)
			{
			case Scriptable_StateType_Health:
				walk.array(data.health.weaponClasses, data.health.numWeaponClasses, 3);
				walk_asset_array(walk, ASSET_TYPE_WEAPON, data.health.weapons, data.health.numWeapons);
				walk_tag(walk, data.health.script_id, data.health.scrScript_id);
				break;
			case Scriptable_StateType_Scripted:
				walk_tag(walk, data.scripted.script_id, data.scripted.scrScript_id);
				break;
			case Scriptable_StateType_Usable:
				walk_tag(walk, data.usable.script_id, data.usable.scrScript_id);
				walk.script_string(data.usable.hintTag);
				walk.string(data.usable.hintString);
				walk.string(data.usable.hintStringDisabled);
				walk.string(data.usable.hintIcon);
				walk.asset(ASSET_TYPE_IMAGE, data.usable.hintIconImage);
				break;
			default:
				break;
			}
		}

		template <typename Walk>
		void walk_parts(Walk walk, ScriptablePartDef*& field, unsigned int count);

		template <typename Walk>
		void walk_part(Walk walk, ScriptablePartDef& part)
		{
			walk.string(part.name);
			walk.script_string(part.scrName);
			walk_tag(walk, part.tagName, part.scrTagName);

			if (const auto states = walk.array(part.states, part.numStates, 7))
			{
				for (auto i = 0u; i < part.numStates; i++)
				{
					walk_state_base(walk, states[i].base);
					walk_state_data(walk, states[i]);
				}
			}

			walk_parts(walk, part.childParts, part.numChildParts);

			if (const auto overrides = walk.array(part.damageTagOverrides, part.numDamageTagOverrides, 7))
			{
				for (auto i = 0u; i < part.numDamageTagOverrides; i++)
				{
					walk_tag(walk, overrides[i].tag, overrides[i].scrTag);
				}
			}
		}

		template <typename Walk>
		void walk_parts(Walk walk, ScriptablePartDef*& field, const unsigned int count)
		{
			if (const auto parts = walk.array(field, count, 7))
			{
				for (auto i = 0u; i < count; i++)
				{
					walk_part(walk, parts[i]);
				}
			}
		}

		template <typename Walk>
		void walk_scriptable(Walk walk, ScriptableDef& asset)
		{
			walk.asset(ASSET_TYPE_SCRIPTABLE, asset.nextScriptableDef);
			walk_parts(walk, asset.parts, asset.numParts);
			walk.script_string(asset.animationTreeName);
			walk_asset_array(walk, ASSET_TYPE_XMODEL, asset.models, asset.numXModels);
		}

		template <typename Walk>
		void walk_composite_model(Walk walk, XCompositeModelDef& asset)
		{
			if (const auto submodels = walk.array(asset.submodels, 10, 7))
			{
				for (auto i = 0; i < 10; i++)
				{
					walk.string(submodels[i].modelName);
					walk.script_string(submodels[i].parentBoneName);
					walk.asset(ASSET_TYPE_XMODEL, submodels[i].model);
				}
			}

			if (const auto composites = walk.array(asset.subCompositeModels, 10, 7))
			{
				for (auto i = 0; i < 10; i++)
				{
					walk.string(composites[i].compositeModelName);
					walk.script_string(composites[i].parentBoneName);
					walk.asset(ASSET_TYPE_XCOMPOSITEMODEL, composites[i].compositeModel);
				}
			}
		}
		void read_events_164(zone_reader& reader, ScriptableEventDef*& field, unsigned int& count);

		void read_event_data_164(zone_reader& reader, ScriptableEventDef& event)
		{
			const auto raw_type = static_cast<unsigned int>(event.type);
			auto& data = event.data;
			if (raw_type == static_cast<unsigned int>(Scriptable_EventType_Model))
			{
				auto* ev = reinterpret_cast<ScriptableEventModel_164*>(&data);
				if (const auto base = reader.read_single(ev->base.base, 7))
				{
					reader.read_string(base->name);
				}
				walk_model_event(read_walk{reader}, ev->base);
				reader.read_string(ev->extraStr20);
				return;
			}
			if (raw_type == static_cast<unsigned int>(Scriptable_EventType_Objective))
			{
				auto* ev = reinterpret_cast<ScriptableEventObjective_164*>(&data);
				if (const auto base = reader.read_single(ev->base, 7))
				{
					reader.read_string(base->name);
				}
				reader.read_string(ev->description);
				reader.read_string(ev->icon);
				reader.read_string(ev->label);
				reader.read_asset(ASSET_TYPE_IMAGE, ev->iconImage);

				ScriptableEventObjectiveDef conv{};
				conv.base = ev->base;
				std::memcpy(&conv.settings, ev->settings, sizeof(conv.settings));
				conv.description = ev->description;
				conv.icon = ev->icon;
				conv.label = ev->label;
				conv.iconImage = ev->iconImage;
				data.objective = conv;
				return;
			}
			if (raw_type >= 0x2C)
			{
				if (const auto base = reader.read_single(data.anonymous.base, 7))
				{
					reader.read_string(base->name);
				}
				switch (raw_type)
				{
				case 0x2C:
				{
					auto* ev = reinterpret_cast<ScriptableEvent2C_164*>(&data);
					reader.read_string(ev->str08);
					reader.read_script_string(ev->scr10);
					break;
				}
				case 0x2E:
				{
					auto* ev = reinterpret_cast<ScriptableEvent2E_164*>(&data);
					reader.read_string(ev->str08);
					reader.read_asset(ASSET_TYPE_VFX, ev->fx10.particleSystemDef);
					break;
				}
				case 0x2F:
				{
					auto* ev = reinterpret_cast<ScriptableEvent2F_164*>(&data);
					reader.read_string(ev->str08);
					reader.read_string(ev->str10);
					read_events_164(reader, ev->eventsA, ev->countA);
					read_events_164(reader, ev->eventsB, ev->countB);
					break;
				}
				case 0x30:
				{
					auto* ev = reinterpret_cast<ScriptableEvent30_164*>(&data);
					reader.read_string(ev->str10);
					break;
				}
				case 0x31:
				{
					auto* ev = reinterpret_cast<ScriptableEvent31_164*>(&data);
					read_events_164(reader, ev->eventsA, ev->countA);
					read_events_164(reader, ev->eventsB, ev->countB);
					break;
				}
				default:
					break;
				}
				return;
			}

			if (raw_type == static_cast<unsigned int>(Scriptable_EventType_Random))
			{
				if (const auto base = reader.read_single(data.anonymous.base, 7))
				{
					reader.read_string(base->name);
				}
				read_events_164(reader, data.random.eventsA, data.random.eventACount);
				read_events_164(reader, data.random.eventsB, data.random.eventBCount);
				return;
			}
			if (raw_type == static_cast<unsigned int>(Scriptable_EventType_Animation))
			{
				if (const auto base = reader.read_single(data.anonymous.base, 7))
				{
					reader.read_string(base->name);
				}
				reader.read_asset(ASSET_TYPE_XANIMPARTS, data.animation.animation);
				read_events_164(reader, data.animation.eventsAtEnd, data.animation.eventAtEndCount);
				return;
			}
			if (raw_type == static_cast<unsigned int>(Scriptable_EventType_NoteTrack))
			{
				if (const auto base = reader.read_single(data.anonymous.base, 7))
				{
					reader.read_string(base->name);
				}
				if (const auto note_tracks = reader.read_array(data.noteTrack.noteTracks, 7, data.noteTrack.noteTrackCount))
				{
					for (auto i = 0u; i < data.noteTrack.noteTrackCount; i++)
					{
						walk_tag(read_walk{reader}, note_tracks[i].noteTrackName, note_tracks[i].scrNoteTrackName);
						read_events_164(reader, note_tracks[i].events, note_tracks[i].numEvents);
					}
				}
				return;
			}
			if (raw_type == static_cast<unsigned int>(Scriptable_EventType_ClientViewSelector))
			{
				if (const auto base = reader.read_single(data.anonymous.base, 7))
				{
					reader.read_string(base->name);
				}
				read_events_164(reader, data.clientViewSelector.events1p, data.clientViewSelector.event1pCount);
				read_events_164(reader, data.clientViewSelector.events3p, data.clientViewSelector.event3pCount);
				return;
			}
			if (raw_type == static_cast<unsigned int>(Scriptable_EventType_TeamSelector))
			{
				if (const auto base = reader.read_single(data.anonymous.base, 7))
				{
					reader.read_string(base->name);
				}
				read_events_164(reader, data.teamSelector.eventsPass, data.teamSelector.eventPassCount);
				read_events_164(reader, data.teamSelector.eventsFail, data.teamSelector.eventFailCount);
				return;
			}
			if (raw_type == static_cast<unsigned int>(Scriptable_EventType_GravityArc))
			{
				if (const auto base = reader.read_single(data.anonymous.base, 7))
				{
					reader.read_string(base->name);
				}
				read_events_164(reader, data.gravityArc.eventsAtEnd, data.gravityArc.eventAtEndCount);
				return;
			}

			walk_event_data(read_walk{reader}, event);
		}

		void read_events_164(zone_reader& reader, ScriptableEventDef*& field, unsigned int& count)
		{
			const auto events = reader.read_array(field, 7, count);
			if (!events)
			{
				return;
			}

			for (auto i = 0u; i < count; i++)
			{
				reader.read_string(events[i].base.name);
				read_event_data_164(reader, events[i]);
			}

			auto kept = 0u;
			for (auto i = 0u; i < count; i++)
			{
				if (static_cast<unsigned int>(events[i].type) < 0x2C)
				{
					events[kept++] = events[i];
				}
			}

			count = kept;
			if (count == 0)
			{
				field = nullptr;
			}
		}

		void read_state_base_164(zone_reader& reader, ScriptableStateBaseDef& base)
		{
			reader.read_string(base.name);
			read_events_164(reader, base.events, base.numEvents);
		}

		void read_parts_164(zone_reader& reader, ScriptablePartDef*& field, const unsigned int count)
		{
			if (const auto parts = reader.read_array(field, 7, count))
			{
				for (auto i = 0u; i < count; i++)
				{
					auto& part = parts[i];
					reader.read_string(part.name);
					reader.read_script_string(part.scrName);
					walk_tag(read_walk{reader}, part.tagName, part.scrTagName);

					if (const auto states = reader.read_array(part.states, 7, part.numStates))
					{
						for (auto j = 0u; j < part.numStates; j++)
						{
							read_state_base_164(reader, states[j].base);
							auto& data = states[j].data;
							if (const auto base = reader.read_single(data.simple.base, 7))
							{
								read_state_base_164(reader, *base);
							}
							switch (states[j].type)
							{
							case Scriptable_StateType_Health:
								reader.read_array(data.health.weaponClasses, 3, data.health.numWeaponClasses);
								reader.read_asset_array(ASSET_TYPE_WEAPON, data.health.weapons, data.health.numWeapons);
								walk_tag(read_walk{reader}, data.health.script_id, data.health.scrScript_id);
								break;
							case Scriptable_StateType_Scripted:
								walk_tag(read_walk{reader}, data.scripted.script_id, data.scripted.scrScript_id);
								break;
							case Scriptable_StateType_Usable:
								walk_tag(read_walk{reader}, data.usable.script_id, data.usable.scrScript_id);
								reader.read_script_string(data.usable.hintTag);
								reader.read_string(data.usable.hintString);
								reader.read_string(data.usable.hintStringDisabled);
								reader.read_string(data.usable.hintIcon);
								reader.read_asset(ASSET_TYPE_IMAGE, data.usable.hintIconImage);
								break;
							default:
								break;
							}
						}
					}

					read_parts_164(reader, part.childParts, part.numChildParts);
					if (const auto overrides = reader.read_array(part.damageTagOverrides, 7, part.numDamageTagOverrides))
					{
						for (auto j = 0u; j < part.numDamageTagOverrides; j++)
						{
							walk_tag(read_walk{reader}, overrides[j].tag, overrides[j].scrTag);
						}
					}
				}
			}
		}
	}

	void scriptable_def::read(zone_reader& reader, ScriptableDef* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		walk_scriptable(read_walk{reader}, *asset);
		reader.pop_stream();
	}

	void scriptable_def::read_164(zone_reader& reader, ScriptableDef_164* raw, ScriptableDef* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(raw->name);
		asset->name = raw->name;
		reader.read_asset(ASSET_TYPE_SCRIPTABLE, raw->nextScriptableDef);
		read_parts_164(reader, raw->parts, raw->numParts);
		reader.read_script_string(raw->animationTreeName);

		reader.push_stream(XFILE_BLOCK_RUNTIME);
		reader.read_array(raw->animationTreeDef, 7, 2);
		reader.pop_stream();

		reader.read_asset_array(ASSET_TYPE_XMODEL, raw->models, raw->numXModels);
		reader.pop_stream();

		asset->name = raw->name;
		asset->nextScriptableDef = raw->nextScriptableDef;
		asset->flags = raw->flags;
		asset->numParts = raw->numParts;
		asset->parts = raw->parts;
		asset->maxNumDynEntsRequired = raw->maxNumDynEntsRequired;
		asset->partCount = raw->partCount;
		asset->serverInstancedPartCount = raw->serverInstancedPartCount;
		asset->serverControlledPartCount = raw->serverControlledPartCount;
		asset->maxNumDynEntPartsBase = raw->maxNumDynEntPartsBase;
		asset->maxNumDynEntPartsForSpawning = raw->maxNumDynEntPartsForSpawning;
		asset->eventStreamSizeRequiredServer = raw->eventStreamSizeRequiredServer;
		asset->eventStreamSizeRequiredClient = raw->eventStreamSizeRequiredClient;
		asset->usablePartCount = raw->usablePartCount;
		asset->ffMemCost = raw->ffMemCost;
		asset->animationTreeName = raw->animationTreeName;
		asset->viewRadius = raw->viewRadius;
		asset->networkLODRangeOverride = raw->networkLODRangeOverride;
		asset->networkLODRangeOverrideDistance = raw->networkLODRangeOverrideDistance;
		asset->numXModels = raw->numXModels;
		asset->models = raw->models;
		asset->spatialActivationMode = raw->spatialActivationMode;
	}

	void scriptable_def::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		walk_scriptable(write_walk{zone, buf}, *dest);
		buf->pop_stream();
	}

	void scriptable_def::dump(ScriptableDef* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("scriptable\\"s + asset->name + ".scriptableb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);
		walk_scriptable(dump_walk{dump}, *asset);
		dump.close();
	}

	ScriptableDef* scriptable_def::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("scriptable\\"s + name + ".scriptableb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing scriptable \"%s\"...", name.data());

		auto* asset = read.read_single<ScriptableDef>();
		asset->name = read.read_string();
		walk_scriptable(parse_script_walk{{read}, this->script_strings_}, *asset);
		read.close();
		return asset;
	}

	void scriptable_def::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<ScriptableDef>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void scriptable_def::load_depending(zone_base* zone)
	{
		if (this->referenced())
		{
			return;
		}

		walk_scriptable(depend_walk{zone}, *this->asset_);
	}

	void scriptable_def::prepare(zone_buffer* buf, zone_memory* mem)
	{
		if (!this->referenced())
		{
			walk_scriptable(prepare_walk{buf, this->script_strings_}, *this->asset_);
		}
	}

	std::string scriptable_def::name()
	{
		return this->name_;
	}

	std::int32_t scriptable_def::type()
	{
		return ASSET_TYPE_SCRIPTABLE;
	}

	void composite_model::read(zone_reader& reader, XCompositeModelDef* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		walk_composite_model(read_walk{reader}, *asset);
		reader.pop_stream();
	}

	void composite_model::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		walk_composite_model(write_walk{zone, buf}, *dest);
		buf->pop_stream();
	}

	void composite_model::dump(XCompositeModelDef* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open("xcompositemodel\\"s + asset->name + ".xcompositemodelb"))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);
		walk_composite_model(dump_walk{dump}, *asset);
		dump.close();
	}

	XCompositeModelDef* composite_model::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open("xcompositemodel\\"s + name + ".xcompositemodelb"))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing xcompositemodel \"%s\"...", name.data());

		auto* asset = read.read_single<XCompositeModelDef>();
		asset->name = read.read_string();
		walk_composite_model(parse_script_walk{{read}, this->script_strings_}, *asset);
		read.close();
		return asset;
	}

	void composite_model::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<XCompositeModelDef>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void composite_model::load_depending(zone_base* zone)
	{
		if (this->referenced())
		{
			return;
		}

		walk_composite_model(depend_walk{zone}, *this->asset_);
	}

	void composite_model::prepare(zone_buffer* buf, zone_memory* mem)
	{
		if (!this->referenced())
		{
			walk_composite_model(prepare_walk{buf, this->script_strings_}, *this->asset_);
		}
	}

	std::string composite_model::name()
	{
		return this->name_;
	}

	std::int32_t composite_model::type()
	{
		return ASSET_TYPE_XCOMPOSITEMODEL;
	}
}
