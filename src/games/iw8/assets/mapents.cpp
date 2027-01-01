#include <std_include.hpp>
#include "mapents.hpp"

namespace zonetool::iw8
{
	namespace
	{
		template <typename Walk>
		void walk_client_triggers(Walk walk, ClientTriggers& triggers)
		{
			auto& map_triggers = triggers.trigger;
			walk.array(map_triggers.models, map_triggers.count, 3);
			walk.array(map_triggers.hulls, map_triggers.hullCount, 3);
			walk.array(map_triggers.slabs, map_triggers.slabCount, 3);

			const auto count = map_triggers.count;
			walk.array(triggers.triggerString, triggers.triggerStringLength, 0);
			walk.array(triggers.visionSetTriggers, count, 1);
			walk.array(triggers.triggerType, count, 1);
			walk.array(triggers.origins, count, 3);
			walk.array(triggers.scriptDelay, count, 3);
			walk.array(triggers.priority, count, 3);
			walk.array(triggers.audioTriggers, count, 1);
			walk.array(triggers.blendLookup, count, 1);
			walk.array(triggers.npcTriggers, count, 1);
			walk.array(triggers.audioStateIds, count, 1);
			walk_asset_array(walk, ASSET_TYPE_SOUND_BANK_TRANSIENT, triggers.detailSoundBank, count);
			walk.array(triggers.audioRvbPanInfo, count, 3);
			walk.array(triggers.parent, count, 1);

			if (const auto links = walk.array(triggers.linkTo, count, 7))
			{
				for (auto i = 0u; i < count; i++)
				{
					walk.array(links[i], 1, 3);
				}
			}

			walk_spatial_tree(walk, triggers.spatialTree);
		}

		template <typename Walk>
		void walk_spawn_points(Walk walk, SpawnPointRecordList& list)
		{
			if (const auto spawns = walk.array(list.spawns, list.spawnsCount, 3))
			{
				for (auto i = 0u; i < list.spawnsCount; i++)
				{
					walk.script_string(spawns[i].name);
					walk.script_string(spawns[i].target);
					walk.script_string(spawns[i].script_noteworthy);
				}
			}
		}

		template <typename Walk>
		void walk_splines(Walk walk, SplineRecordList& list)
		{
			const auto splines = walk.array(list.splines, list.splineCount, 7);
			if (!splines)
			{
				return;
			}

			for (auto i = 0u; i < list.splineCount; i++)
			{
				if (const auto points = walk.array(splines[i].splinePoints, splines[i].splinePointCount, 3))
				{
					for (auto j = 0u; j < splines[i].splinePointCount; j++)
					{
						walk.script_string(points[j].splineNodeLabel);
						walk.script_string(points[j].targetname);
						walk.script_string(points[j].target);
						walk.script_string(points[j].string);
					}
				}
			}
		}

		template <typename Walk>
		void walk_client_models(Walk walk, MapEnts& asset)
		{
			if (const auto models = walk.array(asset.clientModels, asset.numClientModels, 7))
			{
				for (auto i = 0u; i < asset.numClientModels; i++)
				{
					walk.asset(ASSET_TYPE_XMODEL, models[i].model);
					walk.script_string(models[i].animationTreeName);
					walk.asset(ASSET_TYPE_XANIMPARTS, models[i].animation);
					walk.script_string(models[i].name);
				}
			}
		}

		template <typename Walk>
		void walk_population_tree(Walk walk, SpatialPartition_Population_Tree& tree)
		{
			walk.array(tree.partitions, tree.partitionCount, 3);
			walk.array(tree.extents, tree.partitionCount, 3);
		}

		template <typename Walk>
		void walk_population(Walk walk, SpatialPartition_Population*& field)
		{
			const auto population = walk.array(field, 1, 7);
			if (!population)
			{
				return;
			}

			if (const auto tree = walk.array(population->tree, 1, 7))
			{
				walk_population_tree(walk, *tree);
			}

			walk.array(population->buckets, population->partitionCount, 3);
		}

		template <typename Walk>
		void walk_transient_map(Walk walk, SpatialPartition_Population_TransientMap*& field)
		{
			const auto map = walk.array(field, 1, 7);
			if (!map)
			{
				return;
			}

			if (const auto partitions = walk.array(map->partitionsForTransient, map->transientCount, 7))
			{
				for (auto i = 0u; i < map->transientCount; i++)
				{
					walk.array(partitions[i].array, partitions[i].wordCount, 3);
				}
			}
		}

		template <typename Walk>
		void walk_scriptable_map_ents(Walk walk, ScriptableMapEnts& ents)
		{
			if (const auto instances = walk.array(ents.mapInstances, ents.mapInstanceCount, 7))
			{
				for (auto i = 0u; i < ents.mapInstanceCount; i++)
				{
					auto& instance = instances[i];
					walk.asset(ASSET_TYPE_SCRIPTABLE, instance.initialDef);
					walk.script_string(instance.classname);
					walk.script_string(instance.target);
					walk.script_string(instance.targetname);
					walk.script_string(instance.script_linkname);
					walk.script_string(instance.script_linkto);
					walk.script_string(instance.script_noteworthy);
				}
			}

			for (auto& dynents : ents.reservedDynents)
			{
				walk.array(dynents.reservedDynents, dynents.numReservedDynents, 3);
			}

			if (const auto tree = walk.array(ents.spatialPopulationTree, 1, 7))
			{
				walk_population_tree(walk, *tree);
			}
		}

		template <typename Walk>
		void walk_spawn_group(Walk walk, SpawnGroup& group)
		{
			walk.array(group.points, group.pointCount, 3);

			if (const auto clusters = walk.array(group.clusters, group.clusterCount, 7))
			{
				for (auto i = 0u; i < group.clusterCount; i++)
				{
					walk.array(clusters[i].points, clusters[i].pointCount, 1);
				}
			}

			if (const auto zones = walk.array(group.zones, group.zoneCount, 7))
			{
				for (auto i = 0u; i < group.zoneCount; i++)
				{
					walk.script_string(zones[i].name);
					walk.array(zones[i].points, zones[i].pointCount, 1);
					walk.array(zones[i].clusters, zones[i].clusterCount, 1);
				}
			}
		}

		template <typename Walk>
		void walk_alias_list_pointer(Walk walk, SndAliasList*& field)
		{
			if (const auto list = walk.array(field, 1, 7))
			{
				walk_alias_list(walk, *list);
			}
		}

		template <typename Walk>
		void walk_client_side_effects(Walk walk, ClientSideEffects& effects)
		{
			if (const auto oneshots = walk.array(effects.oneshotEffects, effects.oneshotEffectCount, 7))
			{
				for (auto i = 0u; i < effects.oneshotEffectCount; i++)
				{
					walk.asset(ASSET_TYPE_VFX, oneshots[i].effect.particleSystemDef);
					walk.string(oneshots[i].effectSound.name);
				}
			}

			walk_spatial_tree(walk, effects.oneshotEffectsTree);
			walk.array(effects.oneshotSoundIndices, effects.oneshotSoundCount, 3);

			if (const auto exploders = walk.array(effects.exploders, effects.exploderCount, 7))
			{
				for (auto i = 0u; i < effects.exploderCount; i++)
				{
					walk.asset(ASSET_TYPE_VFX, exploders[i].effect.particleSystemDef);
					walk.string(exploders[i].effectSound.name);
					walk_alias_list_pointer(walk, exploders[i].aliasList);
					walk.script_string(exploders[i].name);
				}
			}

			if (const auto sounds = walk.array(effects.intervalSounds, effects.intervalSoundCount, 7))
			{
				for (auto i = 0u; i < effects.intervalSoundCount; i++)
				{
					walk.string(sounds[i].effectSound.name);
					walk_alias_list_pointer(walk, sounds[i].aliasList);
				}
			}

			if (const auto sounds = walk.array(effects.loopSounds, effects.loopSoundCount, 7))
			{
				for (auto i = 0u; i < effects.loopSoundCount; i++)
				{
					walk.string(sounds[i].effectSound.name);
					walk_alias_list_pointer(walk, sounds[i].aliasList);
				}
			}

			walk_spatial_tree(walk, effects.soundsSpatialTree);

			if (const auto ents = walk.array(effects.reactiveEnts, effects.reactiveEntCount, 7))
			{
				for (auto i = 0u; i < effects.reactiveEntCount; i++)
				{
					walk.asset(ASSET_TYPE_VFX, ents[i].effect.particleSystemDef);
					walk.string(ents[i].effectSound.name);
					walk_alias_list_pointer(walk, ents[i].aliasList);
				}
			}

			walk_spatial_tree(walk, effects.reactiveSpatialTree);
		}

		template <typename Walk>
		void walk_create_fx(Walk walk, CreateFxAssetData& data)
		{
			if (const auto palette = walk.array(data.fxPalette, data.fxPaletteCount, 3))
			{
				for (auto i = 0u; i < data.fxPaletteCount; i++)
				{
					walk.script_string(palette[i].aliasName);
					walk.script_string(palette[i].effectPath);
				}
			}
		}

		template <typename Walk>
		void walk_server_side_effects(Walk walk, ServerSideEffects& effects)
		{
			if (const auto exploders = walk.array(effects.exploders, effects.exploderCount, 3))
			{
				for (auto i = 0u; i < effects.exploderCount; i++)
				{
					walk.script_string(exploders[i].name);
					walk.script_string(exploders[i].earthquakeName);
					walk.script_string(exploders[i].rumbleName);
				}
			}
		}

		template <typename Walk>
		void walk_mayhem_scenes(Walk walk, MapEnts& asset)
		{
			if (const auto scenes = walk.array(asset.mayhemScenes, asset.numMayhemScenes, 7))
			{
				for (auto i = 0u; i < asset.numMayhemScenes; i++)
				{
					walk.asset(ASSET_TYPE_MAYHEM, scenes[i].mayhem);
					walk.array(scenes[i].linkTo, 1, 3);
					walk.script_string(scenes[i].scriptName);
				}
			}
		}

		template <typename Walk>
		void walk_spawners(Walk walk, SpawnerList& list)
		{
			const auto spawners = walk.array(list.spawnerList, list.spawnerCount, 7);
			if (!spawners)
			{
				return;
			}

			for (auto i = 0u; i < list.spawnerCount; i++)
			{
				auto& spawner = spawners[i];
				if (const auto fields = walk.array(spawner.fields, spawner.numFields, 3))
				{
					for (auto j = 0u; j < spawner.numFields; j++)
					{
						walk.script_string(fields[j].key);
						walk.script_string(fields[j].value);
					}
				}

				walk.script_string(spawner.targetname);
				walk.script_string(spawner.classname);
			}
		}

		template <typename Walk>
		void walk_map_ents(Walk walk, MapEnts& asset)
		{
			walk.array(asset.entityString, asset.numEntityChars, 0);
			walk_map_triggers(walk, asset.trigger);
			walk_client_triggers(walk, asset.clientTrigger);
			walk.array(asset.clientTriggerBlend.blendNodes, asset.clientTriggerBlend.numClientTriggerBlendNodes, 3);
			walk_spawn_points(walk, asset.spawnList);
			walk_splines(walk, asset.splineList);
			walk.array(asset.havokEntsShapeData, asset.havokEntsShapeDataSize, 15);

			if (const auto cmodels = walk.array(asset.cmodels, asset.numSubModels, 7))
			{
				for (auto i = 0u; i < asset.numSubModels; i++)
				{
					walk.asset(ASSET_TYPE_PHYSICSASSET, cmodels[i].physicsAsset);
				}
			}

			walk_asset_array(walk, ASSET_TYPE_EDGE_LIST, asset.edgeLists, asset.numEdgeLists);
			walk_spatial_tree(walk, asset.edgeListSpatialTree);
			walk_client_models(walk, asset);
			walk.array(asset.dynEntListIds, asset.dynEntityListsCount, 1);

			for (auto& population : asset.dynEntSpatialPopulation)
			{
				walk_population(walk, population);
			}

			for (auto& map : asset.dynEntSpatialTransientMap)
			{
				walk_transient_map(walk, map);
			}

			if (const auto anchors = walk.array(asset.clientEntAnchors, asset.clientEntAnchorCount, 3))
			{
				for (auto i = 0u; i < asset.clientEntAnchorCount; i++)
				{
					walk.script_string(anchors[i].name);
				}
			}

			walk_scriptable_map_ents(walk, asset.scriptableMapEnts);
			walk_spawn_group(walk, asset.spawnGroupLoot);
			walk_client_side_effects(walk, asset.clientSideEffects);
			walk_create_fx(walk, asset.createFxAssetData);
			walk.script_strings(asset.exploderNames, asset.exploderNameTotal);
			walk_server_side_effects(walk, asset.serverSideEffects);
			walk_mayhem_scenes(walk, asset);
			walk_spawners(walk, asset.spawners);
			walk.array(asset.audioPASpeakers, asset.audioPASpeakerCount, 3);
			walk.array(asset.audioPropNodes, asset.numAudioPropNodes, 3);
			walk.array(asset.audioPropEdges, asset.numAudioPropEdges, 1);

			if (const auto lookups = walk.array(asset.collmapLookups, asset.numCollmaps, 7))
			{
				for (auto i = 0u; i < asset.numCollmaps; i++)
				{
					walk.string(lookups[i].targetName);
				}
			}
		}
	}

	void map_ents::read(zone_reader& reader, MapEnts* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		walk_map_ents(read_walk{reader}, *asset);
		reader.pop_stream();
	}

	void map_ents::read_164(zone_reader& reader, MapEnts_164* raw, MapEnts* asset)
	{
		std::memcpy(asset, raw->beforeClientTrigger, sizeof(raw->beforeClientTrigger));
		std::memcpy(reinterpret_cast<char*>(&asset->clientTrigger) + sizeof(ClientTriggers),
			raw->betweenClientTriggerAndSpawnGroup, sizeof(raw->betweenClientTriggerAndSpawnGroup));
		std::memcpy(reinterpret_cast<char*>(&asset->clientSideEffects) + sizeof(ClientSideEffects),
			raw->tail, sizeof(raw->tail));

		auto walk = read_walk{reader};
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		walk.array(asset->entityString, asset->numEntityChars, 0);
		walk_map_triggers(walk, asset->trigger);

		{
			auto& t = raw->clientTrigger;
			auto& mt = t.trigger;
			reader.read_array(mt.models, 3, mt.count);
			reader.read_array(mt.hulls, 3, mt.hullCount);
			reader.read_array(mt.slabs, 3, mt.slabCount);

			const auto count = mt.count;
			reader.read_array(t.triggerString, 0, t.triggerStringLength);
			reader.read_array(t.visionSetTriggers, 1, count);
			reader.read_array(t.triggerType, 1, count);
			reader.read_array(t.origins, 3, count);
			reader.read_array(t.scriptDelay, 3, count);
			reader.read_array(t.priority, 3, count);
			reader.read_array(t.audioTriggers, 1, count);
			reader.read_array(t.blendLookup, 1, count);
			reader.read_array(t.npcTriggers, 1, count);
			reader.read_array(t.audioStateIds, 1, count);
			reader.read_asset_array(ASSET_TYPE_SOUND_BANK_TRANSIENT, t.detailSoundBank, count);
			reader.read_array(t.audioRvbPanInfo, 3, count);
			reader.read_array(t.extraAudio98, 1, count);
			reader.read_array(t.parent, 1, count);
			if (const auto links = reader.read_array(t.linkTo, 7, count))
			{
				for (auto i = 0u; i < count; i++)
				{
					reader.read_single(links[i], 3);
				}
			}
			walk_spatial_tree(walk, t.spatialTree);

			asset->clientTrigger.trigger = t.trigger;
			asset->clientTrigger.triggerStringLength = t.triggerStringLength;
			asset->clientTrigger.triggerString = t.triggerString;
			asset->clientTrigger.visionSetTriggers = t.visionSetTriggers;
			asset->clientTrigger.triggerType = t.triggerType;
			asset->clientTrigger.origins = t.origins;
			asset->clientTrigger.scriptDelay = t.scriptDelay;
			asset->clientTrigger.priority = t.priority;
			asset->clientTrigger.audioTriggers = t.audioTriggers;
			asset->clientTrigger.blendLookup = t.blendLookup;
			asset->clientTrigger.npcTriggers = t.npcTriggers;
			asset->clientTrigger.audioStateIds = t.audioStateIds;
			asset->clientTrigger.detailSoundBank = t.detailSoundBank;
			asset->clientTrigger.audioRvbPanInfo = t.audioRvbPanInfo;
			asset->clientTrigger.parent = t.parent;
			asset->clientTrigger.linkTo = t.linkTo;
			asset->clientTrigger.spatialTree = t.spatialTree;
		}

		walk.array(asset->clientTriggerBlend.blendNodes, asset->clientTriggerBlend.numClientTriggerBlendNodes, 3);
		walk_spawn_points(walk, asset->spawnList);
		walk_splines(walk, asset->splineList);
		walk.array(asset->havokEntsShapeData, asset->havokEntsShapeDataSize, 15);

		if (const auto cmodels = walk.array(asset->cmodels, asset->numSubModels, 7))
		{
			for (auto i = 0u; i < asset->numSubModels; i++)
			{
				walk.asset(ASSET_TYPE_PHYSICSASSET, cmodels[i].physicsAsset);
			}
		}

		walk_asset_array(walk, ASSET_TYPE_EDGE_LIST, asset->edgeLists, asset->numEdgeLists);
		walk_spatial_tree(walk, asset->edgeListSpatialTree);
		walk_client_models(walk, *asset);
		walk.array(asset->dynEntListIds, asset->dynEntityListsCount, 1);

		for (auto& population : asset->dynEntSpatialPopulation)
		{
			walk_population(walk, population);
		}
		for (auto& map : asset->dynEntSpatialTransientMap)
		{
			walk_transient_map(walk, map);
		}
		if (const auto anchors = walk.array(asset->clientEntAnchors, asset->clientEntAnchorCount, 3))
		{
			for (auto i = 0u; i < asset->clientEntAnchorCount; i++)
			{
				walk.script_string(anchors[i].name);
			}
		}

		walk_scriptable_map_ents(walk, asset->scriptableMapEnts);

		{
			auto& sg = raw->spawnGroupLoot;
			if (const auto entries = reader.read_array(sg.nameEntries, 7, sg.nameEntryCount))
			{
				for (auto i = 0u; i < sg.nameEntryCount; i++)
				{
					reader.read_string(entries[i].name);
				}
			}
			reader.read_array(sg.points, 3, sg.pointCount);
			if (const auto clusters = reader.read_array(sg.clusters, 7, sg.clusterCount))
			{
				for (auto i = 0u; i < sg.clusterCount; i++)
				{
					reader.read_array(clusters[i].points, 1, clusters[i].count);
				}
			}
			if (const auto zones = reader.read_array(sg.zones, 7, sg.zoneCount))
			{
				for (auto i = 0u; i < sg.zoneCount; i++)
				{
					reader.read_string(zones[i].name);
					if (const auto subs = reader.read_array(zones[i].subZones, 7, zones[i].subCount))
					{
						for (auto j = 0u; j < zones[i].subCount; j++)
						{
							reader.read_array(subs[j].arrayA, 1, subs[j].countA);
							reader.read_array(subs[j].arrayB, 1, subs[j].countB);
						}
					}
				}
			}
			if (const auto tails = reader.read_array(sg.tails, 7, sg.tailCount))
			{
				for (auto i = 0u; i < sg.tailCount; i++)
				{
					reader.read_string(tails[i].name);
					reader.read_array(tails[i].bytes, 0, sg.nameEntryCount);
				}
			}

			asset->spawnGroupLoot = {};
		}

		{
			const auto read_alias_ptr = [&](SndAliasList*& field)
			{
				if (const auto list = reader.read_single(field, 7))
				{
					read_alias_list_164(reader, *list);
				}
			};

			auto& fx = raw->clientSideEffects;
			if (const auto oneshots = reader.read_array(fx.oneshotEffects, 7, fx.oneshotEffectCount))
			{
				for (auto i = 0u; i < fx.oneshotEffectCount; i++)
				{
					reader.read_asset(ASSET_TYPE_VFX, oneshots[i].effect.particleSystemDef);
					reader.read_string(oneshots[i].effectSound.name);
				}
			}
			walk_spatial_tree(walk, fx.oneshotEffectsTree);
			reader.read_array(fx.oneshotSoundIndices, 3, fx.oneshotSoundCount);

			if (const auto exploders = reader.read_array(fx.exploders, 7, fx.exploderCount))
			{
				for (auto i = 0u; i < fx.exploderCount; i++)
				{
					reader.read_asset(ASSET_TYPE_VFX, exploders[i].effect.particleSystemDef);
					reader.read_string(exploders[i].effectSound.name);
					read_alias_ptr(exploders[i].aliasList);
					reader.read_script_string(exploders[i].name);
				}
			}
			if (const auto sounds = reader.read_array(fx.intervalSounds, 7, fx.intervalSoundCount))
			{
				for (auto i = 0u; i < fx.intervalSoundCount; i++)
				{
					reader.read_string(sounds[i].effectSound.name);
					read_alias_ptr(sounds[i].aliasList);
				}
			}
			if (const auto sounds = reader.read_array(fx.loopSounds, 7, fx.loopSoundCount))
			{
				for (auto i = 0u; i < fx.loopSoundCount; i++)
				{
					reader.read_string(sounds[i].effectSound.name);
					read_alias_ptr(sounds[i].aliasList);
				}
			}
			if (const auto extras = reader.read_array(fx.extra58, 7, fx.extra58Count))
			{
				for (auto i = 0u; i < fx.extra58Count; i++)
				{
					reader.read_string(extras[i].effectSound.name);
					read_alias_ptr(extras[i].aliasList);
				}
			}
			if (const auto extras = reader.read_array(fx.extra68, 7, fx.extra68Count))
			{
				for (auto i = 0u; i < fx.extra68Count; i++)
				{
					reader.read_string(extras[i].effectSound.name);
					read_alias_ptr(extras[i].aliasList);
				}
			}
			walk_spatial_tree(walk, fx.soundsSpatialTree);
			if (const auto ents = reader.read_array(fx.reactiveEnts, 7, fx.reactiveEntCount))
			{
				for (auto i = 0u; i < fx.reactiveEntCount; i++)
				{
					reader.read_asset(ASSET_TYPE_VFX, ents[i].effect.particleSystemDef);
					reader.read_string(ents[i].effectSound.name);
					read_alias_ptr(ents[i].aliasList);
				}
			}
			walk_spatial_tree(walk, fx.reactiveSpatialTree);
			if (const auto extras = reader.read_array(fx.extra98, 3, fx.extra98Count))
			{
				for (auto i = 0u; i < fx.extra98Count; i++)
				{
					reader.read_script_string(extras[i].strA);
					reader.read_script_string(extras[i].strB);
				}
			}
			reader.read_array(fx.extraA8, 1, fx.extraA8Count);

			asset->clientSideEffects.oneshotEffectCount = fx.oneshotEffectCount;
			asset->clientSideEffects.oneshotEffects = fx.oneshotEffects;
			asset->clientSideEffects.oneshotEffectsTree = fx.oneshotEffectsTree;
			asset->clientSideEffects.oneshotSoundCount = fx.oneshotSoundCount;
			asset->clientSideEffects.oneshotSoundIndices = fx.oneshotSoundIndices;
			asset->clientSideEffects.exploderCount = fx.exploderCount;
			asset->clientSideEffects.exploders = fx.exploders;
			asset->clientSideEffects.intervalSoundCount = fx.intervalSoundCount;
			asset->clientSideEffects.intervalSounds = fx.intervalSounds;
			asset->clientSideEffects.loopSoundCount = fx.loopSoundCount;
			asset->clientSideEffects.loopSounds = fx.loopSounds;
			asset->clientSideEffects.soundsSpatialTree = fx.soundsSpatialTree;
			asset->clientSideEffects.reactiveEntCount = fx.reactiveEntCount;
			asset->clientSideEffects.reactiveEnts = fx.reactiveEnts;
			asset->clientSideEffects.reactiveSpatialTree = fx.reactiveSpatialTree;
		}

		walk_create_fx(walk, asset->createFxAssetData);
		walk.script_strings(asset->exploderNames, asset->exploderNameTotal);
		walk_server_side_effects(walk, asset->serverSideEffects);
		walk_mayhem_scenes(walk, *asset);
		walk_spawners(walk, asset->spawners);
		walk.array(asset->audioPASpeakers, asset->audioPASpeakerCount, 3);
		walk.array(asset->audioPropNodes, asset->numAudioPropNodes, 3);
		walk.array(asset->audioPropEdges, asset->numAudioPropEdges, 1);

		if (const auto lookups = walk.array(asset->collmapLookups, asset->numCollmaps, 7))
		{
			for (auto i = 0u; i < asset->numCollmaps; i++)
			{
				walk.string(lookups[i].targetName);
			}
		}
		reader.pop_stream();
	}

	void map_ents::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		walk_map_ents(write_walk{zone, buf}, *dest);
		buf->pop_stream();
	}

	void map_ents::dump(MapEnts* asset)
	{
		assetmanager::dumper dump;
		if (!dump.open(asset->name + ".mapents"s))
		{
			return;
		}

		dump.dump_single(asset);
		dump.dump_string(asset->name);
		walk_map_ents(dump_walk{dump}, *asset);
		dump.close();
	}

	MapEnts* map_ents::parse(const std::string& name, zone_memory* mem)
	{
		assetmanager::reader read(mem);
		if (!read.open(name + ".mapents"s))
		{
			return nullptr;
		}

		ZONETOOL_INFO("Parsing mapents \"%s\"...", name.data());

		auto* asset = read.read_single<MapEnts>();
		asset->name = read.read_string();
		walk_map_ents(parse_script_walk{{read}, this->script_strings_}, *asset);
		read.close();
		return asset;
	}

	void map_ents::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<MapEnts>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = this->parse(name, mem);
	}

	void map_ents::load_depending(zone_base* zone)
	{
		if (this->referenced())
		{
			return;
		}

		walk_map_ents(depend_walk{zone}, *this->asset_);
	}

	void map_ents::prepare(zone_buffer* buf, zone_memory* mem)
	{
		if (!this->referenced())
		{
			walk_map_ents(prepare_walk{buf, this->script_strings_}, *this->asset_);
		}
	}

	std::string map_ents::name()
	{
		return this->name_;
	}

	std::int32_t map_ents::type()
	{
		return ASSET_TYPE_MAP_ENTS;
	}
}
