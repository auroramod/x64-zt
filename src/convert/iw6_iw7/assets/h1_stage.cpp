#include <std_include.hpp>

#include "../include.hpp"
#include "gfximage.hpp"
#include "h1_stage.hpp"
#include "lightmap.hpp"
#include "material.hpp"
#include "sound.hpp"
#include "techset/light_loop.hpp"

#include "../../iw6_h1/converter.hpp"
#include "../../h1_iw7/level_script.hpp"
#include "../../h1_iw7/assets/gfximage.hpp"
#include "../../h1_iw7/assets/material.hpp"
#include "../../h1_iw7/assets/sound.hpp"

#include <game.hpp>
#include <iw6/zone/loader.hpp>

namespace zonetool::convert::h1_iw7
{
	const converter& definition();
}

namespace zonetool::iw6::converter::iw7::h1_stage
{
	namespace
	{
		namespace to_h1 = zonetool::iw6::converter::h1;
		namespace target = zonetool::h1;

		std::shared_ptr<database> source_assets;
		std::shared_ptr<database> h1_assets;
		std::unique_ptr<utils::memory::allocator> h1_memory;

		void add_asset(const std::int32_t type, const char* name, void* asset)
		{
			const db_scope scope(*h1_assets);
			db_add_asset(type, name, asset);
		}

		template <typename S, typename T>
		void add_assets(const XAssetType source_type, const target::XAssetType target_type, T*(*convert)(S*, utils::memory::allocator&))
		{
			std::vector<S*> assets;
			db_enum_assets(source_type, [&](void* header)
			{
				assets.emplace_back(static_cast<S*>(header));
			});

			for (auto* asset : assets)
			{
				add_asset(target_type, get_asset_name(source_type, asset), convert(asset, *h1_memory));
			}
		}

		template <typename T>
		void link(const target::XAssetType type, T*& reference)
		{
			if (reference)
			{
				const db_scope scope(*h1_assets);
				reference = static_cast<T*>(db_find_asset(type, *reinterpret_cast<const char* const*>(reference)));
			}
		}

		void link_effect(const FxEffectDefRef& source, target::FxEffectDefRef& reference)
		{
			const db_scope scope(*h1_assets);
			reference.handle = source.handle ? static_cast<target::FxEffectDef*>(db_find_asset(target::ASSET_TYPE_FX, source.handle->name)) : nullptr;
		}

		target::MaterialTechniqueSet* convert_techset(MaterialTechniqueSet* asset, utils::memory::allocator& allocator)
		{
			auto* new_asset = allocator.allocate<target::MaterialTechniqueSet>();
			new_asset->name = asset->name;
			new_asset->flags = asset->flags;
			new_asset->worldVertFormat = asset->worldVertFormat;
			return new_asset;
		}

		target::GfxImage* convert_image(GfxImage* asset, utils::memory::allocator&)
		{
			if (asset->streamed)
			{
				const auto stream_files = get_image_stream_files(asset);
				const db_scope scope(*h1_assets);
				set_image_stream_files(asset, stream_files);
			}

			return reinterpret_cast<target::GfxImage*>(asset);
		}

		target::Material* convert_material(Material* asset, utils::memory::allocator& allocator)
		{
			if (!asset->techniqueSet)
			{
				auto* new_asset = allocator.allocate<target::Material>();
				new_asset->name = asset->name;
				return new_asset;
			}

			auto* new_asset = to_h1::material::convert(asset, allocator);
			if (std::string_view(asset->techniqueSet->name).starts_with("wc_sky"))
			{
				new_asset->constantCount = 1;
				new_asset->constantTable = allocator.allocate<target::MaterialConstantDef>();
				new_asset->constantTable->literal[0] = to_h1::rawfile::get_sky_intensity()[3];
			}

			new_asset->techniqueSet = reinterpret_cast<target::MaterialTechniqueSet*>(asset->techniqueSet);
			link(target::ASSET_TYPE_TECHNIQUE_SET, new_asset->techniqueSet);
			return new_asset;
		}

		target::XModel* convert_model(XModel* asset, utils::memory::allocator& allocator)
		{
			auto* new_asset = to_h1::xmodel::convert(asset, allocator);
			new_asset->materialHandles = allocator.allocate_array<target::Material*>(asset->numsurfs);
			for (auto i = 0; asset->materialHandles && i < asset->numsurfs; i++)
			{
				new_asset->materialHandles[i] = reinterpret_cast<target::Material*>(asset->materialHandles[i]);
				link(target::ASSET_TYPE_MATERIAL, new_asset->materialHandles[i]);
			}

			for (auto& lod : new_asset->lodInfo)
			{
				link(target::ASSET_TYPE_XMODEL_SURFS, lod.modelSurfs);
			}

			link(target::ASSET_TYPE_PHYSPRESET, new_asset->physPreset);
			link(target::ASSET_TYPE_PHYSCOLLMAP, new_asset->physCollmap);
			return new_asset;
		}

		void link_visual(const target::FxElemType type, target::FxElemVisuals& visual)
		{
			switch (type)
			{
			case target::FX_ELEM_TYPE_MODEL:
				link(target::ASSET_TYPE_XMODEL, visual.model);
				break;
			case target::FX_ELEM_TYPE_RUNNER:
				link(target::ASSET_TYPE_FX, visual.effectDef.handle);
				break;
			case target::FX_ELEM_TYPE_SOUND:
			case target::FX_ELEM_TYPE_VECTORFIELD:
			case target::FX_ELEM_TYPE_OMNI_LIGHT:
			case target::FX_ELEM_TYPE_SPOT_LIGHT:
			case target::FX_ELEM_TYPE_PARTICLE_SIM_ANIMATION:
				break;
			default:
				link(target::ASSET_TYPE_MATERIAL, visual.material);
				break;
			}
		}

		bool is_quad(const target::FxElemType type)
		{
			return type == target::FX_ELEM_TYPE_SPRITE_BILLBOARD || type == target::FX_ELEM_TYPE_SPRITE_ORIENTED || type == target::FX_ELEM_TYPE_SPRITE_ROTATED
				|| type == target::FX_ELEM_TYPE_TAIL || type == target::FX_ELEM_TYPE_LINE;
		}

		void set_light_share(const FxElemDef& source, target::FxElemDef& elem)
		{
			if (!is_quad(elem.elemType) || elem.elemLitType == target::FX_ELEM_LIT_TYPE_NONE || elem.elemLitType == target::FX_ELEM_LIT_TYPE_LIGHTGRID_FRAME_VERTEX)
			{
				return;
			}

			const auto lit = source.litUnlitBlendFactor * source.litHDRScalar;
			const auto scale = lit + (1.0f - source.litUnlitBlendFactor) * source.unlitHDRScalar;
			if (scale <= 0.0f)
			{
				return;
			}

			const auto is_scaled = elem.hdrLightingFrac == 0.0f; // emissive material
			elem.hdrLightingFrac = lit / scale;
			for (auto i = 0; !is_scaled && elem.visSamples && i <= elem.visStateIntervalCount; i++)
			{
				for (auto channel = 0; channel < 3; channel++)
				{
					elem.visSamples[i].base.color[channel] *= scale;
					elem.visSamples[i].amplitude.color[channel] *= scale;
				}
			}
		}

		void link_effects()
		{
			std::vector<FxEffectDef*> effects;
			db_enum_assets(ASSET_TYPE_FX, [&](void* header)
			{
				effects.emplace_back(static_cast<FxEffectDef*>(header));
			});

			for (const auto* source : effects)
			{
				auto* effect = reinterpret_cast<target::FxEffectDef*>(const_cast<FxEffectDef*>(source));
				link(target::ASSET_TYPE_FX, effect);
				for (auto i = 0; i < source->elemDefCountLooping + source->elemDefCountOneShot + source->elemDefCountEmission; i++)
				{
					auto& elem = effect->elemDefs[i];
					link_effect(source->elemDefs[i].effectOnImpact, elem.effectOnImpact);
					link_effect(source->elemDefs[i].effectOnDeath, elem.effectOnDeath);
					link_effect(source->elemDefs[i].effectEmitted, elem.effectEmitted);
					set_light_share(source->elemDefs[i], elem);

					if (elem.elemType == target::FX_ELEM_TYPE_DECAL)
					{
						for (auto j = 0; elem.visuals.markArray && j < elem.visualCount; j++)
						{
							for (auto& material : elem.visuals.markArray[j].materials)
							{
								link(target::ASSET_TYPE_MATERIAL, material);
							}
						}
						continue;
					}

					auto* visuals = elem.visualCount > 1 ? elem.visuals.array : &elem.visuals.instance;
					for (auto j = 0; visuals && j < elem.visualCount; j++)
					{
						link_visual(elem.elemType, visuals[j]);
					}
				}
			}
		}

		target::RawFile* make_rawfile(const std::string& name, const std::string& text, utils::memory::allocator& allocator)
		{
			auto* asset = allocator.allocate<target::RawFile>();
			asset->name = allocator.duplicate_string(name);
			asset->buffer = allocator.duplicate_string(text);
			asset->len = static_cast<int>(text.size());
			return asset;
		}

		target::RawFile* convert_vision(RawFile* asset, utils::memory::allocator& allocator)
		{
			auto* new_asset = to_h1::rawfile::convert(asset, allocator);
			const auto text = std::string(new_asset->buffer, new_asset->len);
			return make_rawfile(asset->name, std::regex_replace(text, std::regex("r_filmEnable \"[^\"]*\""), "r_filmEnable \"0\""), allocator); // the clut has the grade
		}

		bool is_level_script(const std::string& name)
		{
			const auto map = filesystem::get_fastfile();
			return name == std::format("maps/mp/{}.gsc", map) || name == std::format("maps/mp/{}_fx.gsc", map)
				|| name == std::format("maps/mp/{}_precache.gsc", map) || name == std::format("maps/createfx/{}_fx.gsc", map)
				|| convert::h1_iw7::level_script::is_shared(name.substr(0, name.rfind('.')));
		}

		target::RawFile* convert_script(ScriptFile* asset, utils::memory::allocator& allocator)
		{
			const auto name = to_h1::scriptfile::convert_name(asset->name);
			return is_level_script(name) ? make_rawfile(name, to_h1::scriptfile::decompile_script(asset), allocator) : nullptr;
		}

		void add_level_scripts()
		{
			std::vector<ScriptFile*> scripts;
			db_enum_assets(ASSET_TYPE_SCRIPTFILE, [&](void* header)
			{
				scripts.emplace_back(static_cast<ScriptFile*>(header));
			});

			for (auto* script : scripts)
			{
				if (auto* rawfile = convert_script(script, *h1_memory))
				{
					add_asset(target::ASSET_TYPE_RAWFILE, rawfile->name, rawfile);
				}
			}
		}

		target::ScriptableDef* convert_scriptable(ScriptableDef* asset, utils::memory::allocator& allocator)
		{
			auto* new_asset = to_h1::scriptabledef::convert(asset, allocator);
			link(target::ASSET_TYPE_XMODEL, new_asset->baseModel);
			for (auto& part : std::span(new_asset->parts, new_asset->partCount))
			{
				for (auto& state : std::span(part.states, part.stateCount))
				{
					for (auto& event : std::span(state.onEnterEvents, state.onEnterEventCount))
					{
						if (event.type == target::SCRIPTABLE_EVENT_MODEL)
						{
							link(target::ASSET_TYPE_XMODEL, event.data.setModel.model);
						}
						else if (event.type == target::SCRIPTABLE_EVENT_FX)
						{
							link(target::ASSET_TYPE_FX, event.data.playFx.handle);
						}
						else if (event.type == target::SCRIPTABLE_EVENT_PHYSICSLAUNCH)
						{
							link(target::ASSET_TYPE_XMODEL, event.data.physicsLaunch.model);
						}
					}
				}
			}

			new_asset->notetracks = allocator.allocate_array<target::ScriptableNotetrackDef>(asset->notetrackCount);
			for (auto i = 0u; i < asset->notetrackCount; i++)
			{
				auto& notetrack = new_asset->notetracks[i];
				static_assert(sizeof(notetrack) == sizeof(asset->notetracks[i]));
				std::memcpy(&notetrack, &asset->notetracks[i], sizeof(notetrack));
				if (notetrack.type == target::SCRIPTABLE_NT_FX)
				{
					link(target::ASSET_TYPE_FX, notetrack.data.playFx.handle);
				}
			}

			return new_asset;
		}

		target::clipMap_t* convert_clipmap(clipMap_t* asset, utils::memory::allocator& allocator)
		{
			auto* new_asset = to_h1::clipmap::convert(asset, allocator);
			if (asset->mapEnts)
			{
				new_asset->mapEnts = to_h1::mapents::convert(asset->mapEnts, allocator);
			}

			auto& models = new_asset->info.sCollisionData;
			for (auto i = 0u; i < models.numStaticModels; i++)
			{
				link(target::ASSET_TYPE_XMODEL, models.staticModelList[i].xmodel);
			}

			for (auto i = 0; i < 2; i++)
			{
				for (auto j = 0; j < new_asset->dynEntCount[i]; j++)
				{
					auto& entity = new_asset->dynEntDefList[i][j];
					link(target::ASSET_TYPE_XMODEL, entity.baseModel);
					link(target::ASSET_TYPE_FX, entity.destroyFx);
					link(target::ASSET_TYPE_PHYSPRESET, entity.physPreset);
				}
			}

			std::unordered_map<const ScriptableDef*, target::ScriptableDef*> scriptables;
			for (auto i = 0u; i < new_asset->scriptableMapEnts.instanceCount; i++)
			{
				auto* source = asset->scriptableMapEnts.instances[i].def;
				if (source && !scriptables.contains(source))
				{
					scriptables[source] = convert_scriptable(source, allocator);
				}

				auto& instance = new_asset->scriptableMapEnts.instances[i];
				instance.def = source ? scriptables[source] : nullptr;
				link(target::ASSET_TYPE_XMODEL, instance.currentModel);
			}

			return new_asset;
		}

		target::GfxWorld* convert_world(GfxWorld* asset, utils::memory::allocator& allocator)
		{
			auto* new_asset = to_h1::gfxworld::convert(asset, allocator);
			for (auto i = 0u; i < new_asset->surfaceCount; i++)
			{
				link(target::ASSET_TYPE_MATERIAL, new_asset->dpvs.surfaces[i].material);
			}

			for (auto i = 0u; i < new_asset->dpvs.smodelCount; i++)
			{
				link(target::ASSET_TYPE_XMODEL, new_asset->dpvs.smodelDrawInsts[i].model);
			}

			link(target::ASSET_TYPE_MATERIAL, new_asset->sun.spriteMaterial);
			link(target::ASSET_TYPE_MATERIAL, new_asset->sun.flareMaterial);
			return new_asset;
		}

		std::optional<std::string> read_stream_pixels(const target::GfxImage* image, const unsigned int stream)
		{
			return gfximage::read_stream_pixels(reinterpret_cast<const GfxImage*>(image), stream);
		}

		void add_source_assets() // the stage runs in the scope of the H1 assets
		{
			source_assets = db_create();
			for (const auto type : {ASSET_TYPE_MATERIAL, ASSET_TYPE_TECHNIQUE_SET, ASSET_TYPE_VERTEXSHADER, ASSET_TYPE_DOMAINSHADER, ASSET_TYPE_PIXELSHADER, ASSET_TYPE_VERTEXDECL, ASSET_TYPE_IMAGE, ASSET_TYPE_GFXWORLD, ASSET_TYPE_SOUND, ASSET_TYPE_RAWFILE})
			{
				db_enum_assets(type, [&](void* header)
				{
					const db_scope scope(*source_assets);
					db_add_asset(type, get_asset_name(type, header), header);
				});
			}
		}

		bool dump_native_material(const char* name)
		{
			const db_scope scope(*source_assets);
			return material::dump(name);
		}

		bool dump_native_effect(const char* name, const target::converter::iw7::material::effect_use& use, const char* output_name)
		{
			if (use.lit && use.geometry != target::converter::iw7::material::effect_geometry::quad)
			{
				ZONETOOL_WARNING("Material \"%s\" is not native: lit effect", name);
				return false;
			}

			const db_scope scope(*source_assets);
			return material::dump_effect(name, use, output_name);
		}

		bool keeps_vertex_layers(const char* name)
		{
			const db_scope scope(*source_assets);
			return material::keeps_vertex_layers(name);
		}

		bool reads_vertex_light(const char* name)
		{
			const db_scope scope(*source_assets);
			return material::reads_vertex_light(name);
		}

		zonetool::iw7::SndAliasList* convert_sound(const std::string& name, utils::memory::allocator& allocator)
		{
			const db_scope scope(*source_assets);
			return sound::convert(name, allocator);
		}

		target::StringTable* convert_table(StringTable* asset, utils::memory::allocator&)
		{
			static_assert(sizeof(StringTable) == sizeof(target::StringTable) && sizeof(StringTableCell) == sizeof(target::StringTableCell));
			return reinterpret_cast<target::StringTable*>(asset);
		}

		void create_assets()
		{
			add_source_assets();
			techset::native::set_specular_scale(std::stof(to_h1::scriptfile::get_map_dvar("r_specularColorScale", "2.5")));
			h1_assets = db_create();
			h1_memory = std::make_unique<utils::memory::allocator>();

			add_assets(ASSET_TYPE_TECHNIQUE_SET, target::ASSET_TYPE_TECHNIQUE_SET, convert_techset);
			add_assets(ASSET_TYPE_IMAGE, target::ASSET_TYPE_IMAGE, convert_image);
			add_assets(ASSET_TYPE_MATERIAL, target::ASSET_TYPE_MATERIAL, convert_material);
			add_assets(ASSET_TYPE_XMODEL_SURFS, target::ASSET_TYPE_XMODEL_SURFS, to_h1::xsurface::convert);
			add_assets(ASSET_TYPE_PHYSPRESET, target::ASSET_TYPE_PHYSPRESET, to_h1::physpreset::convert);
			add_assets(ASSET_TYPE_PHYSCOLLMAP, target::ASSET_TYPE_PHYSCOLLMAP, to_h1::physcollmap::convert);
			add_assets(ASSET_TYPE_XMODEL, target::ASSET_TYPE_XMODEL, convert_model);
			add_assets(ASSET_TYPE_XANIMPARTS, target::ASSET_TYPE_XANIMPARTS, to_h1::xanim::convert);
			add_assets(ASSET_TYPE_FX, target::ASSET_TYPE_FX, to_h1::fxeffectdef::convert);
			link_effects();
			add_assets(ASSET_TYPE_COMWORLD, target::ASSET_TYPE_COMWORLD, to_h1::comworld::convert);
			add_assets(ASSET_TYPE_CLIPMAP, target::ASSET_TYPE_CLIPMAP, convert_clipmap);
			add_assets(ASSET_TYPE_STRINGTABLE, target::ASSET_TYPE_STRINGTABLE, convert_table);
			add_level_scripts();
			if (auto* grade = to_h1::tonemapping::convert_grade(filesystem::get_fastfile(), *h1_memory))
			{
				add_asset(target::ASSET_TYPE_CLUT, grade->name, grade);
			}
		}

		void dump_stage(const std::int32_t type, void* asset)
		{
			const db_scope scope(*h1_assets);
			convert::h1_iw7::definition().dump_asset(type, asset);
		}

		void dump_loaded(const target::XAssetType type, const std::string& name)
		{
			void* asset;
			{
				const db_scope scope(*h1_assets);
				asset = db_find_asset(type, name);
			}

			if (asset)
			{
				dump_stage(type, asset);
			}
		}

		bool has_grade()
		{
			const db_scope scope(*h1_assets);
			return db_find_asset(target::ASSET_TYPE_CLUT, "clut_" + filesystem::get_fastfile());
		}

		void dump_rawfile(RawFile* asset, utils::memory::allocator& allocator)
		{
			const auto map = filesystem::get_fastfile();
			const std::string_view name = asset->name;
			if (name == std::format("maps/createart/{}_fog.gsc", map))
			{
				dump_stage(target::ASSET_TYPE_RAWFILE, to_h1::rawfile::convert_fog(asset, map, allocator));
			}
			else if (name.starts_with("vision/") && has_grade())
			{
				dump_stage(target::ASSET_TYPE_RAWFILE, convert_vision(asset, allocator));
			}
			else
			{
				dump_stage(target::ASSET_TYPE_RAWFILE, to_h1::rawfile::convert(asset, allocator));
			}
		}
	}

	void setup(const std::filesystem::path& target_game_path)
	{
		convert::h1_iw7::definition().setup(target_game_path);
		target::converter::iw7::gfximage::set_stream_reader(read_stream_pixels);
		target::converter::iw7::material::set_native_materials({dump_native_material, keeps_vertex_layers, reads_vertex_light, dump_native_effect});
		target::converter::iw7::sound::set_alias_converter(convert_sound);
	}

	void dump(const std::int32_t type, void* header)
	{
		if (!h1_assets)
		{
			create_assets();
		}

		utils::memory::allocator allocator;
		switch (type)
		{
		case ASSET_TYPE_CLIPMAP:
			dump_loaded(target::ASSET_TYPE_CLIPMAP, static_cast<clipMap_t*>(header)->name);
			break;
		case ASSET_TYPE_COMWORLD:
			dump_loaded(target::ASSET_TYPE_COMWORLD, static_cast<ComWorld*>(header)->name);
			break;
		case ASSET_TYPE_FX:
			dump_loaded(target::ASSET_TYPE_FX, static_cast<FxEffectDef*>(header)->name);
			break;
		case ASSET_TYPE_FXWORLD:
			dump_stage(target::ASSET_TYPE_FXWORLD, to_h1::fxworld::convert(static_cast<FxWorld*>(header), allocator));
			break;
		case ASSET_TYPE_GFXWORLD:
			dump_stage(target::ASSET_TYPE_GFXWORLD, convert_world(static_cast<GfxWorld*>(header), allocator));
			lightmap::dump(static_cast<GfxWorld*>(header));
			break;
		case ASSET_TYPE_GLASSWORLD:
			dump_stage(target::ASSET_TYPE_GLASSWORLD, header);
			break;
		case ASSET_TYPE_IMAGE:
			if (static_cast<GfxImage*>(header)->category != IMG_CATEGORY_WATER) // the materials dump these
			{
				dump_loaded(target::ASSET_TYPE_IMAGE, static_cast<GfxImage*>(header)->name);
			}
			break;
		case ASSET_TYPE_LOCALIZE_ENTRY:
			dump_stage(target::ASSET_TYPE_LOCALIZE_ENTRY, header);
			break;
		case ASSET_TYPE_MATERIAL:
			if (!material::is_effect(static_cast<Material*>(header))) // the effects dump these
			{
				dump_loaded(target::ASSET_TYPE_MATERIAL, static_cast<Material*>(header)->name);
			}
			break;
		case ASSET_TYPE_PATHDATA:
			dump_stage(target::ASSET_TYPE_PATHDATA, to_h1::aipaths::convert(static_cast<PathData*>(header), allocator));
			break;
		case ASSET_TYPE_RAWFILE:
			dump_rawfile(static_cast<RawFile*>(header), allocator);
			break;
		case ASSET_TYPE_SCRIPTFILE:
			dump_loaded(target::ASSET_TYPE_RAWFILE, to_h1::scriptfile::convert_name(static_cast<ScriptFile*>(header)->name));
			break;
		case ASSET_TYPE_TONEMAPPING:
			dump_stage(target::ASSET_TYPE_STRINGTABLE, to_h1::tonemapping::convert(static_cast<ToneMapping*>(header), allocator));
			break;
		case ASSET_TYPE_XMODEL:
			dump_loaded(target::ASSET_TYPE_XMODEL, static_cast<XModel*>(header)->name);
			break;
		case ASSET_TYPE_XMODEL_SURFS:
			dump_loaded(target::ASSET_TYPE_XMODEL_SURFS, static_cast<XModelSurfs*>(header)->name);
			break;
		default:
			break;
		}
	}

	void finish(const std::string& zone_name)
	{
		if (h1_assets)
		{
			const db_scope scope(*h1_assets);
			convert::h1_iw7::definition().finish(zone_name);
		}

		material::finish();
		target::converter::iw7::material::set_native_materials({});
		target::converter::iw7::gfximage::set_stream_reader(nullptr);
		target::converter::iw7::sound::set_alias_converter(nullptr);
		source_assets.reset();
		h1_assets.reset();
		h1_memory.reset();
	}
}
