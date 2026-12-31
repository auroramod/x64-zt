#include <std_include.hpp>

#include "../include.hpp"
#include "particle_system.hpp"
#include "scriptable.hpp"
#include "sound.hpp"
#include "xmodel.hpp"

#include <iw7/assets/rawfile.hpp>
#include <iw7/assets/scriptabledef.hpp>

namespace zonetool::h1
{
	namespace converter::iw7
	{
		namespace scriptable
		{
			namespace
			{
				namespace target = zonetool::iw7;

				std::set<std::string> used_animations;
				std::set<std::string> used_sounds;

				std::string tree_name(const std::string& map)
				{
					return map + "_scriptables";
				}

				const char* to_string(const scr_string_t string)
				{
					const auto* text = string ? SL_ConvertToString(string) : nullptr;
					return text ? text : "";
				}

				target::scr_string_t to_script_string(const char* text)
				{
					return *text ? static_cast<target::scr_string_t>(SL_GetString(text)) : target::scr_string_t{};
				}

				bool is_supported_event(const ScriptableEventType type)
				{
					switch (type)
					{
					case SCRIPTABLE_EVENT_MODEL:
					case SCRIPTABLE_EVENT_FX:
					case SCRIPTABLE_EVENT_SOUND:
					case SCRIPTABLE_EVENT_ANIMATION:
					case SCRIPTABLE_EVENT_EXPLODE:
					case SCRIPTABLE_EVENT_HEALTHDRAIN:
					case SCRIPTABLE_EVENT_PHYSICSLAUNCH:
					case SCRIPTABLE_EVENT_SHAKE:
					case SCRIPTABLE_EVENT_STATECHANGE:
						return true;
					default:
						return false;
					}
				}

				std::span<const ScriptablePartDef> get_parts(const ScriptableDef* def)
				{
					return {def->parts, def->parts ? def->partCount : 0u};
				}

				std::span<const ScriptableStateDef> get_states(const ScriptablePartDef& part)
				{
					return {part.states, part.states ? part.stateCount : 0u};
				}

				std::span<const ScriptableEventDef> get_events(const ScriptableStateDef& state)
				{
					return {state.onEnterEvents, state.onEnterEvents ? state.onEnterEventCount : 0u};
				}

				unsigned int count_events(const ScriptableDef* def, const auto& predicate)
				{
					auto count = 0u;
					for (const auto& part : get_parts(def))
					{
						for (const auto& state : get_states(part))
						{
							count += static_cast<unsigned int>(std::ranges::count_if(get_events(state), predicate));
						}
					}
					return count;
				}

				unsigned int count_events(const ScriptableDef* def, const ScriptableEventType type)
				{
					return count_events(def, [&](const ScriptableEventDef& event) { return event.type == type; });
				}

				bool takes_damage(const ScriptableStateDef& state)
				{
					const auto causes = state.damageFlags & (SCRIPTABLE_DAMAGE_GENERIC | SCRIPTABLE_DAMAGE_SPLASH | SCRIPTABLE_DAMAGE_MELEE);
					const auto attackers = state.damageFlags & (SCRIPTABLE_DAMAGE_PLAYER | SCRIPTABLE_DAMAGE_AI | SCRIPTABLE_DAMAGE_OTHER);
					return state.maxHealth && causes && attackers;
				}

				std::vector<std::string> find_tags(const ScriptablePartDef& part)
				{
					std::vector<std::string> tags;
					for (const auto& state : get_states(part))
					{
						const std::string tag = to_string(state.tagName);
						if (!tag.empty() && std::ranges::find(tags, tag) == tags.end())
						{
							tags.push_back(tag);
						}
					}
					return tags;
				}

				bool has_bone(const XModel* model, const std::string& name)
				{
					return model && model->boneNames && std::any_of(model->boneNames, model->boneNames + model->numBones,
						[&](const scr_string_t bone) { return name == to_string(bone); });
				}

				std::vector<std::string> find_switched_bones(const ScriptableDef* def, const ScriptablePartDef& part)
				{
					auto tags = find_tags(part);
					if (tags.size() < 2)
					{
						return {};
					}

					std::erase_if(tags, [&](const std::string& tag) { return !has_bone(def->baseModel, tag); });
					return tags;
				}

				bool is_server_instanced(const ScriptableInstance& instance)
				{
					const auto* def = instance.def;
					return def->serverInstancePartCount || instance.preBrushModel || instance.postBrushModel
						|| count_events(def, SCRIPTABLE_EVENT_ANIMATION) || count_events(def, SCRIPTABLE_EVENT_EXPLODE)
						|| std::ranges::any_of(get_parts(def), [&](const ScriptablePartDef& part) { return !find_switched_bones(def, part).empty(); });
				}

				target::Scriptable_DamageCause convert_cause(const int flags)
				{
					switch (flags & (SCRIPTABLE_DAMAGE_GENERIC | SCRIPTABLE_DAMAGE_SPLASH | SCRIPTABLE_DAMAGE_MELEE))
					{
					case SCRIPTABLE_DAMAGE_SPLASH:
						return target::Scriptable_DamageCause_SplashOnly;
					case SCRIPTABLE_DAMAGE_GENERIC:
					case SCRIPTABLE_DAMAGE_MELEE:
					case SCRIPTABLE_DAMAGE_GENERIC | SCRIPTABLE_DAMAGE_MELEE:
						return target::Scriptable_DamageCause_NoSplash;
					case SCRIPTABLE_DAMAGE_GENERIC | SCRIPTABLE_DAMAGE_SPLASH:
						return target::Scriptable_DamageCause_NoMelee;
					default:
						return target::Scriptable_DamageCause_All;
					}
				}

				target::Scriptable_Attackers convert_attackers(const int flags)
				{
					switch (flags & (SCRIPTABLE_DAMAGE_PLAYER | SCRIPTABLE_DAMAGE_AI | SCRIPTABLE_DAMAGE_OTHER))
					{
					case SCRIPTABLE_DAMAGE_PLAYER:
						return target::Scriptable_Attackers_PlayerOnly;
					case SCRIPTABLE_DAMAGE_AI:
						return target::Scriptable_Attackers_AIOnly;
					case SCRIPTABLE_DAMAGE_OTHER:
					case SCRIPTABLE_DAMAGE_AI | SCRIPTABLE_DAMAGE_OTHER:
						return target::Scriptable_Attackers_NoPlayer;
					case SCRIPTABLE_DAMAGE_PLAYER | SCRIPTABLE_DAMAGE_OTHER:
						return target::Scriptable_Attackers_NoAI;
					default:
						return target::Scriptable_Attackers_All;
					}
				}

				std::vector<target::ScriptablePartDef*> list_parts(target::ScriptablePartDef& root)
				{
					std::vector parts{&root};
					for (auto i = 0u; i < root.numChildParts; i++)
					{
						parts.push_back(&root.childParts[i]);
					}
					return parts;
				}

				void assign_ids(target::ScriptableDef& def)
				{
					auto flat_id = 0u;
					for (auto* part : list_parts(*def.parts))
					{
						part->flatId = flat_id++;
						if (part->flags & target::SCRIPTABLE_DEFFLAG_SERVER_INSTANCE)
						{
							part->serverInstanceFlatId = def.serverInstancedPartCount++;
						}
						if (part->flags & target::SCRIPTABLE_DEFFLAG_SERVER_CONTROLLED)
						{
							part->serverControlledFlatId = def.serverControlledPartCount++;
						}
					}
				}

				void assign_event_stream(target::ScriptableEventDef& event, unsigned int& server, unsigned int& client)
				{
					if (event.type == target::Scriptable_EventType_Wait)
					{
						event.data.wait.eventStreamBufferOffsetServer = server;
						event.data.wait.eventStreamBufferOffsetClient = client;
						server += 4;
						client += 4;
					}
					else if (event.type == target::Scriptable_EventType_PartDamage)
					{
						event.data.partDamage.eventStreamBufferOffsetServer = server;
						event.data.partDamage.eventStreamBufferOffsetClient = client;
						server += 4;
						client += 4;
					}
					else if (event.type == target::Scriptable_EventType_PFX && event.data.particleFX.loopRate > 0.0f)
					{
						event.data.particleFX.eventStreamBufferOffsetClient = client;
						client += 4;
					}
					else if (event.type == target::Scriptable_EventType_Animation)
					{
						event.data.animation.eventStreamBufferOffsetClient = static_cast<unsigned short>(client);
						client += 12;
					}
					else if (event.type == target::Scriptable_EventType_SpawnDynent)
					{
						event.data.spawnDynent.eventStreamBufferOffsetClient = client;
						client += 4;
					}
				}

				void assign_streams(target::ScriptableDef& def)
				{
					auto server = 0u;
					auto client = 0u;
					const auto parts = list_parts(*def.parts);
					for (auto* part : parts)
					{
						for (const auto& state : std::span(part->states, part->numStates))
						{
							for (auto& event : std::span(state.base.events, state.base.numEvents))
							{
								assign_event_stream(event, server, client);
							}
						}
					}

					for (auto* part : parts)
					{
						part->eventStreamBufferOffsetServer = static_cast<unsigned short>(server);
						part->eventStreamSize = static_cast<unsigned short>(client);
						if (part->flags & target::SCRIPTABLE_DEFFLAG_PART_HAS_HEALTH)
						{
							server += part->flags & target::SCRIPTABLE_DEFFLAG_SERVER_INSTANCE ? 4 : 0;
							client += 4;
						}
					}

					def.eventStreamSizeRequiredServer = static_cast<unsigned short>(server);
					def.eventStreamSize = static_cast<unsigned short>(client);
				}

				class def_converter
				{
				public:
					def_converter(const ScriptableInstance& instance, const target::MapEnts* ents, utils::memory::allocator& allocator)
						: instance_(instance), def_(instance.def), ents_(ents), allocator_(allocator), is_server_(is_server_instanced(instance))
					{
					}

					target::ScriptableDef* convert(const char* name, const std::string& map)
					{
						const auto result = this->allocator_.allocate<target::ScriptableDef>();
						result->name = name;
						result->numParts = 1;
						result->parts = this->allocator_.allocate<target::ScriptablePartDef>();
						result->partCount = this->def_->partCount;
						result->maxNumDynEntsRequired = count_events(this->def_, SCRIPTABLE_EVENT_PHYSICSLAUNCH);
						result->maxNumDynEntPartsBase = 1;
						result->maxNumDynEntPartsForSpawning = result->maxNumDynEntsRequired ? 1 : 0;

						const auto parts = get_parts(this->def_);
						auto& root = *result->parts;
						root.numChildParts = static_cast<unsigned int>(parts.size()) - 1;
						root.childParts = this->allocator_.allocate_array<target::ScriptablePartDef>(root.numChildParts);
						for (auto i = 1u; i < parts.size(); i++)
						{
							auto& child = root.childParts[i - 1];
							this->convert_part(parts[i], i, child);
							child.parentPart = &root;
							root.flags |= child.flags & ~target::SCRIPTABLE_DEFFLAG_PART_HAS_HEALTH;
						}
						this->convert_part(parts[0], 0, root);

						result->flags = root.flags & ~target::SCRIPTABLE_DEFFLAG_PART_HAS_HEALTH;
						if (count_events(this->def_, SCRIPTABLE_EVENT_EXPLODE))
						{
							result->flags |= target::SCRIPTABLE_DEFFLAG_EXPLODES;
						}
						if (result->flags & target::SCRIPTABLE_DEFFLAG_ANIMATED)
						{
							result->animationTreeName = to_script_string(tree_name(map).data());
						}

						assign_ids(*result);
						assign_streams(*result);

						result->numXModels = static_cast<unsigned int>(this->models_.size());
						result->models = this->allocator_.allocate_array<target::XModel*>(this->models_.size());
						std::ranges::copy(this->models_, result->models);
						return result;
					}

				private:
					const ScriptableInstance& instance_;
					const ScriptableDef* def_;
					const target::MapEnts* ents_;
					utils::memory::allocator& allocator_;
					bool is_server_;
					std::vector<target::XModel*> models_;

					template <typename T>
					T* make_reference(const std::string& name)
					{
						const auto result = this->allocator_.allocate<T>();
						result->name = this->allocator_.duplicate_string(name);
						return result;
					}

					target::XModel* convert_model(const XModel* model)
					{
						const auto existing = std::ranges::find_if(this->models_, [&](const target::XModel* other)
						{
							return std::string_view(other->name) == model->name;
						});
						if (existing != this->models_.end())
						{
							return *existing;
						}

						particle_system::require_model(model->name);
						return this->models_.emplace_back(this->make_reference<target::XModel>(model->name));
					}

					static target::ScriptableEventDef& add_event(std::vector<target::ScriptableEventDef>& events, const target::Scriptable_EventType type,
						const int flags = 0)
					{
						auto& event = events.emplace_back();
						event.base.name = "";
						event.base.flags = flags;
						event.type = type;
						return event;
					}

					void add_model(const XModel* model, std::vector<target::ScriptableEventDef>& events)
					{
						auto& event = add_event(events, target::Scriptable_EventType_Model, this->is_server_ ? target::SCRIPTABLE_DEFFLAG_SERVER_INSTANCE : 0);
						event.data.model.model = this->convert_model(model);
						event.data.model.neverMoves = true;
					}

					void add_collision(const XModel* model, std::vector<target::ScriptableEventDef>& events)
					{
						const auto is_base = std::string_view(model->name) == this->def_->baseModel->name;
						const auto brush = is_base ? this->instance_.preBrushModel : this->instance_.postBrushModel;
						if (!brush || brush >= this->ents_->numSubModels || !this->ents_->cmodels[brush].physicsAsset)
						{
							return;
						}

						const auto* name = is_base ? this->def_->baseCollisionBrush : this->def_->destroyedCollisionBrush;
						auto& event = add_event(events, target::Scriptable_EventType_Collision);
						event.data.collision.collmapName = name && *name ? name : model->name;
						event.data.collision.clipmapCModelIndex = brush;
						event.data.collision.neverMoves = true;
					}

					void add_effect(const ScriptableEventFxDef& source, std::vector<target::ScriptableEventDef>& events)
					{
						if (!source.handle || !source.handle->name)
						{
							return;
						}

						auto* effect = db_find_x_asset_header_safe(ASSET_TYPE_FX, source.handle->name).fx;
						if (!effect || !effect->elemDefs)
						{
							ZONETOOL_WARNING("Scriptable \"%s\": effect \"%s\" is not loaded", this->def_->name, source.handle->name);
							return;
						}

						particle_system::dump(effect);
						auto& event = add_event(events, target::Scriptable_EventType_PFX, source.loopTime ? target::SCRIPTABLE_DEFFLAG_UPDATE : 0);
						auto& result = event.data.particleFX;
						const auto name = source.tagUseAngles ? particle_system::asset_name(effect->name) : particle_system::dump_upright(effect);
						result.effectAlias = this->allocator_.duplicate_string(name + ".vfx");
						result.effectDef.u.vfx = this->make_reference<target::ParticleSystemDef>(name);
						result.effectDef.type = target::FX_COMBINED_VFX;
						result.useTagAngles = source.tagUseAngles;
						result.loopRate = source.loopTime / 1000.0f;
						result.allowMissingTag = true;
						result.beamLength = 10.0f; // stock default

						const std::string_view tag = to_string(source.tagName);
						if (!tag.empty())
						{
							result.scrTagCount = 1;
							result.scrTagNames = this->allocator_.allocate<target::scr_string_t>();
							*result.scrTagNames = static_cast<target::scr_string_t>(source.tagName);
							result.useRootOnMissingTag = tag == "tag_origin";
						}
					}

					void add_sound(const ScriptableEventSoundDef& source, std::vector<target::ScriptableEventDef>& events)
					{
						const auto* name = source.alias ? source.alias->aliasName : nullptr;
						if (!name || !*name)
						{
							return;
						}

						const auto* alias = sound::find(name);
						if (!alias || !alias->count)
						{
							ZONETOOL_WARNING("Scriptable \"%s\": sound \"%s\" is not converted", this->def_->name, name);
							return;
						}

						used_sounds.insert(name);
						const auto looping = alias->head->flags.looping != 0;
						auto& event = add_event(events, target::Scriptable_EventType_Sound, looping ? target::SCRIPTABLE_DEFFLAG_UPDATE : 0);
						event.data.sound.tagName = "";
						event.data.sound.soundAlias = name;
						event.data.sound.soundAliasCache = name;
						event.data.sound.looping = looping;
					}

					void add_animation(const ScriptableEventAnimationDef& source, std::vector<target::ScriptableEventDef>& events)
					{
						if (!source.animName || !db_find_x_asset_header_safe(ASSET_TYPE_XANIMPARTS, source.animName).parts)
						{
							ZONETOOL_WARNING("Scriptable \"%s\": animation \"%s\" is not loaded", this->def_->name, source.animName ? source.animName : "");
							return;
						}

						used_animations.insert(source.animName);
						auto& event = add_event(events, target::Scriptable_EventType_Animation, target::SCRIPTABLE_DEFFLAG_SERVER_INSTANCE
							| target::SCRIPTABLE_DEFFLAG_ANIMATED | target::SCRIPTABLE_DEFFLAG_DOBJ | target::SCRIPTABLE_DEFFLAG_UPDATE);
						auto& result = event.data.animation;
						result.animation = this->make_reference<target::XAnimParts>(source.animName);
						result.stateful = source.stateful;
						result.overrideAnimation = source.override;
						result.clientOnlyInMP = true;
						result.startTimeMin = source.timeOffsetMin / 1000.0f;
						result.startTimeMax = source.timeOffsetMax / 1000.0f;
						result.playbackRateMin = source.playbackRateMin / 655.35f;
						result.playbackRateMax = source.playbackRateMax / 655.35f;
						result.blendTime = source.blendTime / 1000.0f;
					}

					static void add_explosion(const ScriptableEventExplodeDef& source, std::vector<target::ScriptableEventDef>& events)
					{
						auto& result = add_event(events, target::Scriptable_EventType_Explosion, target::SCRIPTABLE_DEFFLAG_SERVER_INSTANCE).data.explosion;
						result.tagName = "";
						result.radius = source.radius;
						result.dmgOuter = source.damageMin;
						result.dmgInner = source.damageMax;
					}

					static void add_health_drain(const ScriptableEventHealthDef& source, std::vector<target::ScriptableEventDef>& events)
					{
						auto& result = add_event(events, target::Scriptable_EventType_PartDamage, target::SCRIPTABLE_DEFFLAG_UPDATE).data.partDamage;
						result.partReference.base.name = "";
						result.partReference.type = target::type_1453E1C00;
						result.amountDoT = source.amount;
						result.intervalDoT = source.interval / 1000.0f;
					}

					void add_launch(const ScriptableEventPhysicsDef& source, const char* tag, std::vector<target::ScriptableEventDef>& events)
					{
						if (!source.model)
						{
							return;
						}

						xmodel::request_dynamic_physics(source.model->name, 0.0f);
						auto& result = add_event(events, target::Scriptable_EventType_SpawnDynent).data.spawnDynent;
						result.model = this->convert_model(source.model);
						result.tagName = tag;
						result.scrTagName = to_script_string(tag);
						result.allowCauseVelocity = true;
						result.allowMissingTag = true;
						result.useRootOnMissingTag = true;
					}

					void add_shake(const ScriptableEventShakeDef& source, std::vector<target::ScriptableEventDef>& events)
					{
						if (source.flags & SCRIPTABLE_SHAKE_RUMBLE)
						{
							ZONETOOL_WARNING("Scriptable \"%s\": rumble \"%s\" is not converted", this->def_->name, source.rumbleName);
						}

						if (source.flags & SCRIPTABLE_SHAKE_EARTHQUAKE)
						{
							auto& result = add_event(events, target::Scriptable_EventType_Screenshake).data.screenshake;
							result.isEarthquake = true;
							result.tagName = "";
							result.duration = source.duration / 1000.0f;
							result.radius = source.radius;
							result.scaleEarthquake = source.scaleEarthquake / 655.35f;
						}
					}

					static void add_state_change(const ScriptableEventStateChangeDef& source, std::vector<target::ScriptableEventDef>& events)
					{
						if (source.delayMax)
						{
							auto& wait = add_event(events, target::Scriptable_EventType_Wait, target::SCRIPTABLE_DEFFLAG_UPDATE).data.wait;
							wait.delayMin = source.delayMin / 1000.0f;
							wait.delayMax = source.delayMax / 1000.0f;
						}

						auto& result = add_event(events, target::Scriptable_EventType_StateChange).data.stateChange;
						result.partReference.base.name = "";
						result.partReference.type = target::type_1453E1C00;
						result.stateIdx = source.targetIndex;
					}

					void add_bones(const ScriptablePartDef& part, const ScriptableStateDef& state, std::vector<target::ScriptableEventDef>& events)
					{
						const std::string_view visible = to_string(state.tagName);
						for (const auto& bone : visible.empty() ? std::vector<std::string>{} : find_switched_bones(this->def_, part))
						{
							auto& event = add_event(events, target::Scriptable_EventType_HideShowBone,
								target::SCRIPTABLE_DEFFLAG_SERVER_INSTANCE | target::SCRIPTABLE_DEFFLAG_DOBJ);
							event.data.hideShowBone.tagName = this->allocator_.duplicate_string(bone);
							event.data.hideShowBone.scrTagName = to_script_string(bone.data());
							event.data.hideShowBone.hide = bone != visible;
							event.data.hideShowBone.allowMissingTag = true;
						}
					}

					std::vector<target::ScriptableEventDef> convert_events(const ScriptablePartDef& part, const unsigned int part_index,
						const unsigned int state_index, const XModel*& model)
					{
						std::vector<target::ScriptableEventDef> events;
						const auto& state = part.states[state_index];
						const auto source = get_events(state);
						const auto is_model = [](const ScriptableEventDef& event)
						{
							return event.type == SCRIPTABLE_EVENT_MODEL && event.data.setModel.model;
						};

						const auto model_event = std::ranges::find_if(source, is_model);
						if (part_index == 0)
						{
							if (model_event != source.end())
							{
								model = model_event->data.setModel.model;
							}

							if (state_index == 0 || model_event != source.end())
							{
								this->add_model(model, events);
							}
							this->add_collision(model, events);
						}
						this->add_bones(part, state, events);

						for (const auto& event : source)
						{
							switch (event.type)
							{
							case SCRIPTABLE_EVENT_MODEL:
								if (is_model(event) && part_index)
								{
									this->add_model(event.data.setModel.model, events);
								}
								break;
							case SCRIPTABLE_EVENT_FX:
								this->add_effect(event.data.playFx, events);
								break;
							case SCRIPTABLE_EVENT_SOUND:
								this->add_sound(event.data.playSound, events);
								break;
							case SCRIPTABLE_EVENT_ANIMATION:
								this->add_animation(event.data.playAnim, events);
								break;
							case SCRIPTABLE_EVENT_EXPLODE:
								add_explosion(event.data.doExplosion, events);
								break;
							case SCRIPTABLE_EVENT_HEALTHDRAIN:
								add_health_drain(event.data.healthDrain, events);
								break;
							case SCRIPTABLE_EVENT_PHYSICSLAUNCH:
								this->add_launch(event.data.physicsLaunch, to_string(part.states[state_index ? state_index - 1 : 0].tagName), events);
								break;
							case SCRIPTABLE_EVENT_SHAKE:
								this->add_shake(event.data.shake, events);
								break;
							default:
								break;
							}
						}

						for (const auto& event : source) // a wait stops the events after it
						{
							if (event.type == SCRIPTABLE_EVENT_STATECHANGE)
							{
								add_state_change(event.data.stateChange, events);
							}
						}

						return events;
					}

					void convert_health(const ScriptableStateDef& source, const unsigned int part_index, target::ScriptableStateDef& result)
					{
						const auto transfers = part_index && source.damageParentTransferRate;
						if (!takes_damage(source) && !transfers)
						{
							result.type = target::Scriptable_StateType_Simple;
							return;
						}

						result.type = target::Scriptable_StateType_Health;
						result.base.flags |= target::SCRIPTABLE_DEFFLAG_HAS_HEALTH;
						auto& health = result.data.health;
						health.damagePropagationFromParent = 1.0f;
						health.damagePropagationFromChild = 1.0f;
						if (takes_damage(source))
						{
							health.health = source.maxHealth;
							health.validDamageCause = convert_cause(source.damageFlags);
							health.validAttackers = convert_attackers(source.damageFlags);
						}

						if (part_index)
						{
							health.damagePropagationToParent = source.damageParentTransferRate / 255.0f;
							health.damagePropagationFromParent = source.damageParentReceiveRate / 255.0f;
						}
						else if (std::ranges::any_of(get_parts(this->def_), [](const ScriptablePartDef& part)
						{
							return std::ranges::any_of(get_states(part), [](const ScriptableStateDef& state) { return state.damageParentReceiveRate != 0; });
						}))
						{
							health.damagePropagationToChild = 1.0f;
						}
					}

					void convert_part(const ScriptablePartDef& source, const unsigned int part_index, target::ScriptablePartDef& result)
					{
						const auto states = get_states(source);
						result.name = to_string(source.name);
						result.scrName = static_cast<target::scr_string_t>(source.name);
						result.tagName = "";
						result.numStates = static_cast<unsigned int>(states.size());
						result.states = this->allocator_.allocate_array<target::ScriptableStateDef>(states.size());

						const XModel* model = this->def_->baseModel;
						for (auto i = 0u; i < states.size(); i++)
						{
							auto& state = result.states[i];
							const auto events = this->convert_events(source, part_index, i, model);
							state.base.name = to_string(states[i].name);
							state.base.numEvents = static_cast<unsigned int>(events.size());
							state.base.events = this->allocator_.allocate_array<target::ScriptableEventDef>(events.size());
							std::ranges::copy(events, state.base.events);
							for (auto& event : std::span(state.base.events, state.base.numEvents))
							{
								event.data.anonymous.base = &event.base;
								if (event.type == target::Scriptable_EventType_StateChange || event.type == target::Scriptable_EventType_PartDamage)
								{
									auto& reference = event.type == target::Scriptable_EventType_StateChange
										? event.data.stateChange.partReference : event.data.partDamage.partReference;
									reference.u.__1.base = &reference.base;
								}
								state.base.flags |= event.base.flags;
							}

							state.data.simple.base = &state.base;
							this->convert_health(states[i], part_index, state);
							result.flags |= state.base.flags;
						}

						const auto has_health = std::any_of(result.states, result.states + result.numStates,
							[](const target::ScriptableStateDef& state) { return state.type == target::Scriptable_StateType_Health; });
						if (has_health)
						{
							result.flags |= target::SCRIPTABLE_DEFFLAG_PART_HAS_HEALTH;
							result.flags |= this->is_server_ ? target::SCRIPTABLE_DEFFLAG_SERVER_CONTROLLED : 0;
						}
						result.flags |= this->is_server_ ? target::SCRIPTABLE_DEFFLAG_SERVER_INSTANCE : 0;

						if (part_index && has_health)
						{
							this->convert_damage_tags(source, result);
						}
					}

					void convert_damage_tags(const ScriptablePartDef& source, target::ScriptablePartDef& result)
					{
						const auto tags = find_tags(source);
						if (tags.empty())
						{
							return;
						}

						result.tagName = this->allocator_.duplicate_string(tags[0]);
						result.scrTagName = to_script_string(result.tagName);
						result.numDamageTagOverrides = static_cast<unsigned int>(tags.size()) - 1;
						result.damageTagOverrides = this->allocator_.allocate_array<target::ScriptableDamageTagOverride>(result.numDamageTagOverrides);
						for (auto i = 0u; i < result.numDamageTagOverrides; i++)
						{
							result.damageTagOverrides[i].tag = this->allocator_.duplicate_string(tags[i + 1]);
							result.damageTagOverrides[i].scrTag = to_script_string(result.damageTagOverrides[i].tag);
						}
					}
				};
			}

			bool is_supported(const ScriptableInstance& instance)
			{
				const auto* def = instance.def;
				if (!def || def->type != SCRIPTABLE_TYPE_GENERAL || !def->baseModel || get_parts(def).empty()
					|| count_events(def, [](const ScriptableEventDef& event) { return !is_supported_event(event.type); }))
				{
					return false;
				}

				const auto parts = get_parts(def);
				if (std::ranges::any_of(parts, [](const ScriptablePartDef& part) { return get_states(part).empty(); }))
				{
					return false;
				}

				if (std::ranges::any_of(parts, [](const ScriptablePartDef& part) { return std::ranges::any_of(get_states(part), takes_damage); }))
				{
					return true;
				}

				return !count_events(def, SCRIPTABLE_EVENT_ANIMATION)
					&& (count_events(def, SCRIPTABLE_EVENT_FX) || count_events(def, SCRIPTABLE_EVENT_SOUND));
			}

			unsigned int dynent_count(const ScriptableMapEnts& source)
			{
				auto count = 64u; // reserved dynents
				for (const auto& instance : std::span(source.instances, source.instances ? source.instanceCount : 0u))
				{
					if (is_supported(instance))
					{
						count += (is_server_instanced(instance) ? 0 : 1) + count_events(instance.def, SCRIPTABLE_EVENT_PHYSICSLAUNCH);
					}
				}
				return count;
			}

			std::vector<placement> dump(const clipMap_t* clipmap, const target::MapEnts* ents, utils::memory::allocator& allocator)
			{
				const auto map = std::filesystem::path(clipmap->name).stem().string();
				const auto& source = clipmap->scriptableMapEnts;
				std::map<std::tuple<const ScriptableDef*, unsigned short, unsigned short>, target::ScriptableDef*> defs;
				std::map<std::string, unsigned int> name_counts;
				std::vector<placement> placements;
				for (const auto& instance : std::span(source.instances, source.instances ? source.instanceCount : 0u))
				{
					if (!is_supported(instance))
					{
						continue;
					}

					const auto [def, inserted] = defs.try_emplace({instance.def, instance.preBrushModel, instance.postBrushModel}, nullptr);
					if (inserted)
					{
						const auto index = name_counts[instance.def->name]++;
						const auto name = index ? std::format("{}_{}", instance.def->name, index) : std::string(instance.def->name);
						def->second = def_converter(instance, ents, allocator).convert(allocator.duplicate_string(name), map);
						target::scriptable_def::dump(def->second);
					}

					placements.push_back(
					{
						.def = def->second,
						.origin = std::to_array(instance.origin),
						.angles = std::to_array(instance.angles),
						.targetname = static_cast<target::scr_string_t>(instance.targetname),
					});
				}

				ZONETOOL_INFO("mapents: converted %zu of %u scriptable instances (%zu defs, %zu animations, %zu sounds)", placements.size(),
					source.instanceCount, defs.size(), used_animations.size(), used_sounds.size());
				return placements;
			}

			void dump_animation_tree(const std::string& map)
			{
				if (used_animations.empty())
				{
					return;
				}

				std::string tree;
				for (const auto& animation : used_animations)
				{
					tree += (tree.empty() ? "" : "\r\n") + animation;
				}

				const auto name = std::format("animtrees/{}.atr", tree_name(map));
				target::RawFile rawfile{};
				rawfile.name = name.data();
				rawfile.len = static_cast<int>(tree.size());
				rawfile.buffer = tree.data();
				target::rawfile::dump(&rawfile);
			}

			const std::set<std::string>& animations()
			{
				return used_animations;
			}

			const std::set<std::string>& sound_aliases()
			{
				return used_sounds;
			}

			void clear()
			{
				used_animations.clear();
				used_sounds.clear();
			}
		}
	}
}
