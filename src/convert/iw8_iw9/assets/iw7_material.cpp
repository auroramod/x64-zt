#include <std_include.hpp>

#include "../include.hpp"
#include "iw7_material.hpp"
#include "gfximage.hpp"
#include "material.hpp"

#include <utils/string.hpp>

#include <bit>

namespace zonetool::iw8::converter::iw9::iw7_material
{
	namespace
	{
		using image_map = std::map<std::uint32_t, const GfxImage*>;
		using constant_map = std::map<std::uint32_t, const float*>;
		using hash_list = std::set<std::uint32_t>;

		std::unordered_set<std::string> restored_materials;
		std::unordered_set<std::string> replaced_images;
		utils::memory::allocator restored_memory;

		std::uint32_t hash_name(const std::string_view name)
		{
			auto hash = 0u;
			for (const auto c : name)
			{
				hash = (static_cast<std::uint8_t>(c) | 0x20) ^ (33 * hash);
			}

			return hash;
		}

		std::uint32_t hash_layer_name(const std::string_view name, const std::size_t layer)
		{
			return hash_name(layer ? std::format("{}{}", name, layer) : std::string(name));
		}

		bool has_any(const std::vector<std::string>& tokens, const std::initializer_list<std::string_view> names)
		{
			return std::ranges::any_of(names, [&](const std::string_view name) { return std::ranges::find(tokens, name) != tokens.end(); });
		}

		bool is_map_image(const GfxImage* image)
		{
			return image && image->name && std::string_view(image->name).starts_with("iw7_");
		}

		bool has_native_layout(const Material* asset)
		{
			if (!asset->techniqueSet || !asset->techniqueSet->name || !asset->textureTable || !asset->textureCount || asset->decalVolumeMaterial)
			{
				return false;
			}

			const std::string_view name = asset->techniqueSet->name;
			const auto suffix = name.rfind('_');
			if (suffix == std::string_view::npos || name.size() - suffix != 9
				|| name.substr(suffix + 1).find_first_not_of("0123456789ABCDEF") != std::string_view::npos)
			{
				return false;
			}

			return std::ranges::all_of(std::span(asset->textureTable, asset->textureCount), [](const MaterialTextureDef& texture)
			{
				return texture.image && texture.image->name && (texture.image->name[0] == '$' || is_map_image(texture.image)
					|| std::string_view(texture.image->name).find("_native") != std::string_view::npos);
			});
		}

		bool is_two_sided(const MaterialTechniqueSet* techset)
		{
			for (const auto type : {TECHNIQUE_LIT_FORWARDPLUS_BITMASK, TECHNIQUE_EMISSIVE, TECHNIQUE_DEPTH_PREPASS})
			{
				for (auto i = 0u; techset->maskedTechniques && i < get_technique_count(techset); i++)
				{
					const auto* technique = techset->maskedTechniques[i];
					if (technique && technique->type == type)
					{
						return (technique->stateBits.depthStencilRasterizerBits & GFX_RASTERIZER_CULL_MASK) != GFX_RASTERIZER_CULL_BACK;
					}
				}
			}

			return false;
		}

		techset_traits get_traits(const Material* asset)
		{
			techset_traits result{};
			const auto* loaded = static_cast<const MaterialTechniqueSet*>(db_find_asset(ASSET_TYPE_TECHNIQUE_SET, asset->techniqueSet->name));
			result.source = loaded ? loaded : asset->techniqueSet;
			result.two_sided = is_two_sided(result.source);

			std::string name = asset->techniqueSet->name;
			name.resize(name.size() - 9);
			if (const auto slash = name.find('/'); slash != std::string::npos)
			{
				result.prefix = name.substr(0, slash);
				name.erase(0, slash + 1);
			}

			result.tokens = utils::string::split(name, '_');
			for (const auto& token : result.tokens)
			{
				if (token.size() < 4 || std::string_view("irbmt").find(token[0]) == std::string_view::npos || !std::isdigit(static_cast<unsigned char>(token[1]))
					|| token.back() != token[1])
				{
					continue;
				}

				const auto layer = static_cast<std::size_t>(token[1] - '0');
				result.layers.resize(std::max(result.layers.size(), layer + 1));
				result.layers[layer] = utils::string::split(token, token[1]);
			}

			return result;
		}

		hash_list get_texture_hashes(const techset_traits& traits)
		{
			if (traits.layers.empty())
			{
				hash_list result{hash_name("colorMap")};
				if (has_any(traits.tokens, {"em", "emm"}))
				{
					result.emplace(hash_name("emissiveMap"));
				}

				return result;
			}

			hash_list result;
			for (std::size_t layer = 0; layer < traits.layers.size(); layer++)
			{
				const auto& tokens = traits.layers[layer];
				const auto add = [&](const std::string_view name, const bool used)
				{
					if (used)
					{
						result.emplace(hash_layer_name(name, layer));
					}
				};

				const auto packed = has_any(tokens, {"p", "pa"});
				const auto reveal = has_any(tokens, {"v", "vl"});
				add("colorMap", has_any(tokens, {"c", "cl"}));
				add("normalMap", has_any(tokens, {"n", "nl", "nal", "nbl"}));
				add("emissiveMap", has_any(tokens, {"e", "el"}));
				add("specularMap", !packed && has_any(tokens, {"s", "sl"}));
				add("specOcclusionMap", packed ? has_any(tokens, {"pa"}) || reveal : has_any(tokens, {"o", "ol"}));
				add("revealMap", !packed && reveal);
				add("detailMap", has_any(tokens, {"d", "q"}));
				add("absorptionMap", has_any(tokens, {"am"}));
			}

			return result;
		}

		hash_list get_constant_hashes(const techset_traits& traits)
		{
			hash_list result;
			const auto lit = !traits.layers.empty();
			const auto add = [&](const std::uint32_t hash, const bool used)
			{
				if (used)
				{
					result.emplace(hash);
				}
			};

			const auto sprite = traits.prefix == "elcq";
			add(hash_name("absorptionScale"), has_any(traits.tokens, {"trans"}));
			add(hash_name("subsurfaceParams"), has_any(traits.tokens, {"trans"}));
			add(0xABCECD52, has_any(traits.tokens, {"ssvsc"}));
			add(0xC75417B1, has_any(traits.tokens, {"sref0"}));
			add(hash_name("oceanScrollNormal0"), has_any(traits.tokens, {"osn"}));
			add(hash_name("oceanScrollNormal1"), has_any(traits.tokens, {"osn"}));
			add(hash_name("uvAnimParms"), has_any(traits.tokens, {"ua"}));
			add(hash_name("flagParms"), has_any(traits.tokens, {"flagext"}));
			add(hash_name("flagWave0Parms"), has_any(traits.tokens, {"wv0"}));
			add(hash_name("featherParms"), has_any(traits.tokens, {"zfeather"}) && !has_any(traits.tokens, {"distortion"}));
			add(hash_name("atlasBlendParms"), has_any(traits.tokens, {"tab"}));
			add(hash_name("distortionScale"), has_any(traits.tokens, {"distortion"}));
			add(hash_name("iw7AtlasSize"), sprite);
			add(hash_name("iw7AtlasIndexing"), sprite && has_any(traits.tokens, {"distortion"}));
			add(hash_name("colorTint"), has_any(traits.tokens, {"ct"}));
			add(hash_name("emissiveParams"), has_any(traits.tokens, {"em", "emm"}));
			for (std::size_t layer = 0; lit && layer < traits.layers.size(); layer++)
			{
				const auto& tokens = traits.layers[layer];
				add(hash_layer_name("colorTint", layer), has_any(tokens, {"c", "cl"}));
				add(hash_layer_name("emissiveParams", layer), has_any(tokens, {"e", "el"}));
				add(hash_layer_name("revealParams", layer), has_any(tokens, {"v", "vl"}));
				add(hash_layer_name("detailScale", layer), has_any(tokens, {"d", "q"}));
			}

			return result;
		}

		image_map get_images(const Material* asset, const techset_traits& traits)
		{
			std::vector<const GfxImage*> images;
			for (const auto& texture : std::span(asset->textureTable, asset->textureCount))
			{
				if (!is_map_image(texture.image))
				{
					images.emplace_back(texture.image);
				}
			}

			auto hashes = get_texture_hashes(traits);
			if (hashes.size() == images.size() + 1)
			{
				hashes.erase(hash_name("detailMap"));
			}

			if (hashes.size() != images.size())
			{
				ZONETOOL_WARNING("material \"%s\": %zu images do not match the %zu textures of \"%s\"", asset->name, images.size(), hashes.size(),
					asset->techniqueSet->name);
			}

			image_map result;
			std::ranges::transform(hashes, images, std::inserter(result, result.end()), [](const std::uint32_t hash, const GfxImage* image)
			{
				return std::pair(hash, image);
			});
			return result;
		}

		constant_map get_constants(const Material* asset, const techset_traits& traits)
		{
			auto hashes = get_constant_hashes(traits);
			if (hashes.size() + 1 == asset->constantCount && traits.layers.empty() && has_any(traits.tokens, {"ua"}))
			{
				hashes.emplace(1128936273u);
			}
			if (hashes.size() != asset->constantCount)
			{
				ZONETOOL_WARNING("material \"%s\": %u constants do not match the %zu constants of \"%s\"", asset->name, asset->constantCount, hashes.size(),
					asset->techniqueSet->name);
				return {};
			}

			constant_map result;
			auto index = 0u;
			for (const auto hash : hashes)
			{
				result.emplace(hash, asset->constantTable[index++].literal);
			}

			return result;
		}

		layer_images get_layer_images(const image_map& images, const std::size_t layer)
		{
			const auto find = [&](const std::string_view name)
			{
				const auto image = images.find(hash_layer_name(name, layer));
				return image != images.end() ? image->second : nullptr;
			};

			return
			{
				.color = find("colorMap"),
				.specular = find("specularMap"),
				.normal = find("normalMap"),
				.occlusion = find("specOcclusionMap"),
				.emissive = find("emissiveMap"),
				.mask = nullptr,
				.reveal = find("revealMap"),
				.absorption = find("absorptionMap"),
			};
		}

		const float* find_constant(const constant_map& constants, const std::string_view name, const std::size_t layer = 0)
		{
			const auto constant = constants.find(hash_layer_name(name, layer));
			return constant != constants.end() ? constant->second : nullptr;
		}

		GfxImage* reference(const char* name)
		{
			const auto image = restored_memory.allocate<GfxImage>();
			image->name = name;
			return image;
		}

		GfxImage* image_or(const GfxImage* image, const char* fallback)
		{
			return image ? const_cast<GfxImage*>(image) : reference(fallback);
		}

		struct material_builder
		{
			std::vector<MaterialTextureDef> textures;
			std::vector<MaterialConstantDef> constants;

			void add_texture(const std::size_t index, GfxImage* image)
			{
				this->textures.push_back({static_cast<unsigned char>(index), image});
			}

			void add_constant(const std::size_t index, const std::array<std::uint32_t, 4>& literal)
			{
				auto& constant = this->constants.emplace_back();
				constant.index = static_cast<unsigned char>(index);
				std::memcpy(constant.literal, literal.data(), sizeof(constant.literal));
			}

			void add_constant(const std::size_t index, const std::array<float, 4>& literal)
			{
				this->add_constant(index, std::bit_cast<std::array<std::uint32_t, 4>>(literal));
			}

			void add_constant(const std::size_t index, const float* source, const std::array<float, 4>& fallback)
			{
				this->add_constant(index, source ? std::array{source[0], source[1], source[2], source[3]} : fallback);
			}
		};

		void apply(Material* asset, const techset_traits& traits, const std::string& techset, const material_builder& builder)
		{
			auto* converted = restored_memory.allocate<MaterialTechniqueSet>();
			*converted = *traits.source;
			converted->name = restored_memory.duplicate_string(techset);
			asset->techniqueSet = converted;

			asset->textureCount = static_cast<unsigned char>(builder.textures.size());
			asset->textureTable = restored_memory.allocate_array<MaterialTextureDef>(builder.textures.size());
			std::ranges::copy(builder.textures, asset->textureTable);
			asset->constantCount = static_cast<unsigned char>(builder.constants.size());
			asset->constantTable = restored_memory.allocate_array<MaterialConstantDef>(builder.constants.size());
			std::ranges::copy(builder.constants, asset->constantTable);
		}

		std::string make_effect_techset(const std::string_view prefix, const std::string_view alpha, const std::string_view features, const std::string_view atlas,
			const std::string_view layer)
		{
			return std::format("{}/unlit_6_effect_bad_{}_{}_{}_0_1_0_0_0_{}_0_0_{}_0_0", prefix, alpha, features, atlas, layer, alpha == "tca" ? 3 : 2);
		}

		void add_atlas(const Material* asset, material_builder& builder)
		{
			const auto rows = std::max<std::uint32_t>(asset->textureAtlasRowCount, 1);
			const auto columns = std::max<std::uint32_t>(asset->textureAtlasColumnCount, 1);
			builder.add_constant(MATERIAL_CONSTANT_ATLAS_SIZE, std::array{static_cast<float>(columns), static_cast<float>(rows), 1.0f / columns, 1.0f / rows});
			builder.add_constant(MATERIAL_CONSTANT_ATLAS_INDEXING, std::array<std::uint32_t, 4>{rows * columns, columns - 1, std::bit_width(columns) - 1u, 0});
		}

		void add_feather(const constant_map& constants, material_builder& builder)
		{
			if (const auto* feather = find_constant(constants, "featherParms"); feather && feather[1] > 0.0f)
			{
				builder.add_constant(MATERIAL_CONSTANT_FEATHER_PARMS, std::array{feather[0], feather[1], feather[1], 1.0f});
			}
		}

		void restore_blend_effect(Material* asset, const techset_traits& traits, const layer_images& images, const constant_map& constants)
		{
			const auto* emissive_parms = find_constant(constants, "emissiveParams");
			const auto sprite = traits.prefix == "elcq";
			const auto lit = sprite && !has_any(traits.tokens, {"evc"});
			const auto atlas = asset->textureAtlasRowCount * asset->textureAtlasColumnCount > 1;
			const auto* emissive = sprite ? images.emissive : nullptr;

			material_builder builder;
			builder.add_texture(MATERIAL_TEXTURE_LAYER_COLOR, image_or(gfximage::derive_premultiplied(images.color), "$black"));
			if (emissive)
			{
				builder.add_texture(MATERIAL_TEXTURE_LAYER_EMISSIVE, image_or(has_any(traits.tokens, {"emm"})
					? gfximage::derive_masked_emissive(images.color, emissive) : gfximage::derive_color(emissive), "$black"));
			}

			builder.add_texture(MATERIAL_TEXTURE_LAYER_ALPHA, image_or(gfximage::derive_transmission(images.color, 3), "$white"));
			builder.add_constant(MATERIAL_CONSTANT_SPRITE_BLEND_PARMS, std::array<std::uint32_t, 4>{0xFFFFFFFF, 0x00FF17E7, lit ? 0x4C2B5CD7u : 0x0000BC00u, 0});
			builder.add_constant(MATERIAL_CONSTANT_SPRITE_BLEND_TINT, find_constant(constants, "colorTint"), {1.0f, 1.0f, 1.0f, 1.0f});
			add_feather(constants, builder);
			if (emissive)
			{
				const auto scale = emissive_parms ? emissive_parms[0] : 1.0f;
				builder.add_constant(MATERIAL_CONSTANT_LAYER_EMISSIVE, std::array{scale, scale, scale, 1.0f});
			}

			if (atlas || emissive)
			{
				add_atlas(asset, builder);
			}

			const auto* features = traits.two_sided ? "8802" : "802";
			apply(asset, traits, !sprite ? make_effect_techset(traits.prefix, "ta0", "8803", "4", "10000020b")
				: make_effect_techset(traits.prefix, "ta0", features, emissive ? "3004" : atlas ? "1004" : lit ? "804" : "4",
					emissive ? "10002022b" : lit ? "10004020b" : "10000020b"), builder);
		}

		void restore_additive_effect(Material* asset, const techset_traits& traits, const layer_images& images, const constant_map& constants)
		{
			const auto sprite = traits.prefix == "elcq";
			const auto atlas = sprite && asset->textureAtlasRowCount * asset->textureAtlasColumnCount > 1;
			material_builder builder;
			builder.add_texture(MATERIAL_TEXTURE_LAYER_EMISSIVE, image_or(sprite ? gfximage::derive_premultiplied(images.color) : gfximage::derive_color(images.color), "$black"));
			builder.add_constant(MATERIAL_CONSTANT_EFFECT_COLOR_TINT, find_constant(constants, "colorTint"), {1.0f, 1.0f, 1.0f, 1.0f});
			add_feather(constants, builder);
			if (atlas)
			{
				add_atlas(asset, builder);
			}

			apply(asset, traits, make_effect_techset(traits.prefix, "ta0", !sprite ? "8a03" : traits.two_sided ? "8802" : "802", atlas ? "1004" : "4",
				sprite && has_any(traits.tokens, {"evc"}) ? "100020023" : "100000023"), builder);
		}

		void restore_distortion(Material* asset, const techset_traits& traits, const layer_images& images, const constant_map& constants)
		{
			const auto world = traits.prefix.starts_with("tw");
			material_builder builder;
			builder.add_texture(157, image_or(images.color, "$black"));
			if (asset->textureAtlasRowCount * asset->textureAtlasColumnCount > 1)
			{
				add_atlas(asset, builder);
			}

			builder.add_constant(MATERIAL_CONSTANT_DISTORTION_SCALE, find_constant(constants, "distortionScale"), {});
			apply(asset, traits, world ? "twc/dist_10_distortion_rpl_ta0_0_3_0_0_0" : traits.prefix + "/dist_10_distortion_rpl_ta0_0_2_0_0_0", builder);
		}

		void restore_unlit(Material* asset, const techset_traits& traits, const layer_images& images, const constant_map& constants)
		{
			const auto vertex_color = traits.prefix == "tw" && traits.tokens[0].size() > 1 && traits.tokens[0][1] == 'c';
			const auto multiply = has_any(traits.tokens, {"multiply"});
			const auto add = has_any(traits.tokens, {"add"});
			const auto opaque = has_any(traits.tokens, {"replace"});
			if (opaque)
			{
				asset->cameraRegion = CAMERA_REGION_LIT_OPAQUE;
				asset->sortKey = 2;
			}
			material_builder builder;
			builder.add_texture(MATERIAL_TEXTURE_LAYER_COLOR, image_or(gfximage::derive_color(images.color), "$black"));
			if (!multiply && !add && !opaque)
			{
				builder.add_texture(MATERIAL_TEXTURE_LAYER_MASK, image_or(gfximage::derive_opacity(images.color), "$white"));
			}

			builder.add_constant(MATERIAL_CONSTANT_EFFECT_COLOR_TINT, find_constant(constants, "colorTint"), {1.0f, 1.0f, 1.0f, 1.0f});
			if (const auto* uv_anim = find_constant(constants, "uvAnimParms"))
			{
				builder.add_constant(MATERIAL_CONSTANT_UV_ANIM, uv_anim, {});
			}

			apply(asset, traits, std::format("{}/iw7_unlit_{}{}{}_evc", traits.prefix,
				multiply ? "multiply" : add ? "add" : opaque ? "opaque" : "blend_bad",
				vertex_color ? "_vc" : "", traits.two_sided ? "_2s" : ""), builder);
		}

		GfxImage* get_color(const layer_images& images, const std::vector<std::string>& tokens, const float* tint, const bool premultiply)
		{
			const std::array<float, 3> scale = tint ? std::array{tint[0], tint[1], tint[2]} : std::array{1.0f, 1.0f, 1.0f};
			const auto packed = has_any(tokens, {"p", "pa"});
			const auto* coverage = premultiply && has_any(tokens, {"pa"}) ? images.occlusion : nullptr;
			return image_or(gfximage::derive_color_specular(images.color, images.specular, scale, premultiply, packed, coverage), "$black");
		}

		GfxImage* get_normal(const layer_images& images, const std::vector<std::string>& tokens)
		{
			return image_or(has_any(tokens, {"p", "pa"})
				? gfximage::derive_packed_normal(images.normal, has_any(tokens, {"o", "ol"}))
				: gfximage::derive_normal(images.normal, images.specular, images.occlusion), "$identitynormalmap");
		}

		GfxImage* get_mask(const layer_images& images, const std::vector<std::string>& tokens, const bool cutout = false)
		{
			if (has_any(tokens, {"p", "pa"}))
			{
				return image_or(images.reveal || has_any(tokens, {"v", "vl"}) ? images.occlusion : gfximage::derive_packed_alpha(images.occlusion, cutout), "$white");
			}

			return image_or(images.reveal ? gfximage::derive_reveal_mask(images.color, images.reveal) : gfximage::derive_opacity(images.color, cutout), "$white");
		}

		std::uint32_t get_layer_tint(const float* reveal)
		{
			const auto sharpness = reveal ? std::clamp(std::lround(reveal[0] * 255.0f), 0l, 255l) : 255l;
			return (static_cast<std::uint32_t>(sharpness) << 24) | 0xFFFFFF;
		}

		void add_layer_constants(material_builder& builder, const std::size_t layer, const std::uint32_t flags, const std::uint32_t tint)
		{
			builder.add_constant(MATERIAL_CONSTANT_LAYER_FLAGS + layer, std::array<std::uint32_t, 4>{flags, 0x80003C00, 0x3C003C00, 0});
			builder.add_constant(MATERIAL_CONSTANT_LAYER_TINT + layer, std::array<std::uint32_t, 4>{tint, 0x00FF2FAD, 0x0000BC00, 0});
			builder.add_constant(MATERIAL_CONSTANT_LAYER_RANGES + layer, std::array<std::uint32_t, 4>{0xFF, 0x00FF00FF, 0x4F800000, 0});
		}

		void restore_layered(Material* asset, const techset_traits& traits, const image_map& images, const constant_map& constants)
		{
			const auto count = std::min<std::size_t>(traits.layers.size(), 5);
			material_builder builder;
			auto techset = std::format("twc4/lit_3_lit_rpl_ta1_800800_1002000000000010_0_{0}_{0}_0_0_13810015b_0_0_1_0_0", count);
			for (std::size_t layer = 0; layer < count; layer++)
			{
				const auto& tokens = traits.layers[layer];
				const auto layer_textures = get_layer_images(images, layer);
				const auto* reveal = layer ? find_constant(constants, "revealParams", layer) : nullptr;
				builder.add_texture(MATERIAL_TEXTURE_LAYER_COLOR + layer, get_color(layer_textures, tokens, find_constant(constants, "colorTint", layer), false));
				builder.add_texture(MATERIAL_TEXTURE_LAYER_NORMAL + layer, get_normal(layer_textures, tokens));
				builder.add_texture(MATERIAL_TEXTURE_LAYER_TINT_MASK + layer, reference("$black"));

				auto flags = static_cast<std::uint32_t>(MATERIAL_LAYER_BLEND_NORMAL | MATERIAL_LAYER_BLEND_OCCLUSION | MATERIAL_LAYER_BLEND_GLOSS);
				if (layer)
				{
					techset += std::format("_{}_0_13810015b_0_0_3_0_0", layer);
					builder.add_texture(MATERIAL_TEXTURE_LAYER_MASK + layer, get_mask(layer_textures, tokens));
					flags = has_any(tokens, {"nl", "nal", "nbl"}) ? MATERIAL_LAYER_BLEND_NORMAL : 0u;
					flags |= has_any(tokens, {"o", "ol"}) ? MATERIAL_LAYER_BLEND_OCCLUSION : 0u;
					flags |= has_any(tokens, {"s", "sl"}) ? MATERIAL_LAYER_BLEND_GLOSS : 0u;
					flags |= !tokens.empty() && tokens.front() == "m" ? MATERIAL_LAYER_COLOR_MULTIPLY : 0u;
					flags |= MATERIAL_LAYER_BLEND_MASK | (reveal ? MATERIAL_LAYER_BLEND_HEIGHT : 0u);
				}

				add_layer_constants(builder, layer, flags, get_layer_tint(reveal));
			}

			asset->materialType = MTL_TYPE_WORLD_LAYERED_VERTCOL;
			apply(asset, traits, techset, builder);
		}

		bool restore_rotating_blend(Material* asset, const techset_traits& traits, const layer_images& images, const constant_map& constants)
		{
			const auto* uv_anim = find_constant(constants, "uvAnimParms");
			if (traits.prefix != "tw" || !has_any(traits.tokens, {"blend"}) || !uv_anim || uv_anim[2] == 0.0f)
			{
				return false;
			}

			const auto packed = has_any(traits.layers[0], {"pa"});
			material_builder builder;
			builder.add_texture(MATERIAL_TEXTURE_LAYER_COLOR, image_or(packed ? gfximage::derive_color_alpha(images.color, images.occlusion) : images.color, "$white"));
			builder.add_constant(MATERIAL_CONSTANT_UV_ANIM, uv_anim, {});
			apply(asset, traits, "tw/iw7_lit_blend_vc", builder);
			return true;
		}

		const float* get_uv_anim(const constant_map& constants)
		{
			return find_constant(constants, "oceanScrollNormal0") ? nullptr : find_constant(constants, "uvAnimParms");
		}

		std::string get_waves(const constant_map& constants)
		{
			const auto* wave0 = find_constant(constants, "oceanScrollNormal0");
			const auto* wave1 = find_constant(constants, "oceanScrollNormal1");
			return wave0 && wave1 ? std::format("{}{:.6f}_{:.6f}_{:.6f}_{:.6f}_{:.6f}_{:.6f}_{:.6f}_{:.6f}", material::native_glass_waves,
				wave0[0], wave0[1], wave0[2], wave0[3], wave1[0], wave1[1], wave1[2], wave1[3]) : "";
		}

		void restore_lit(Material* asset, const techset_traits& traits, const image_map& images, const constant_map& constants)
		{
			const auto& tokens = traits.layers[0];
			const auto textures = get_layer_images(images, 0);
			if (restore_rotating_blend(asset, traits, textures, constants))
			{
				return;
			}

			const auto world = traits.prefix == "tw" || traits.prefix == "tb";
			const auto vertex_color = world && traits.tokens[0].size() > 1 && traits.tokens[0][1] == 'c';
			const auto alpha_test = has_any(traits.tokens, {"atest"});
			const auto blend = has_any(traits.tokens, {"blend", "blendadd", "blendaddrgb", "add"});
			const auto glass = has_any(traits.tokens, {"blendadd", "blendaddrgb"}) && asset->cameraRegion == CAMERA_REGION_LIT_TRANS;
			const auto foliage = alpha_test && has_any(traits.tokens, {"trans"});
			const auto wave = alpha_test && !world && traits.prefix != "mo" && find_constant(constants, "flagParms");
			const auto opacity = blend || alpha_test || (world && traits.two_sided);
			const auto emissive = !glass && !alpha_test && textures.emissive;
			const auto* reveal = opacity ? find_constant(constants, "revealParams") : nullptr;
			if (!blend)
			{
				asset->cameraRegion = CAMERA_REGION_LIT_OPAQUE;
				asset->sortKey = 2;
			}
			else if (asset->cameraRegion == CAMERA_REGION_LIT_OPAQUE)
			{
				asset->cameraRegion = CAMERA_REGION_LIT_DECAL;
			}

			auto prefix = traits.prefix == "tb" ? "tw"s : traits.prefix;
			std::string layer = emissive ? "13810017b" : "13810015b";
			std::string techset;
			if (wave)
			{
				techset = foliage ? "tmco/lit_3_lit_alt_ta1_808810_1012000201000011_0_1_1_0_0_138f0035b_0_0_1_0_0"
					: "tmco/lit_3_lit_alt_ta1_808810_1002000000000010_0_1_1_0_0_13830015b_0_0_1_0_0";
				asset->materialType = MTL_TYPE_STATIC_MODEL_VERTCOL_SELFVIS;
			}
			else if (glass)
			{
				if (vertex_color)
				{
					asset->materialType = MTL_TYPE_WORLD_VERTCOL;
				}

				techset = std::format("{}/lit_3_lit_bad_ta1_c02_1002000000000011_0_1_1_0_0_13810035b_0_0_1_0_0{}{}", vertex_color ? prefix + "c" : prefix,
					material::native_glass_suffix, vertex_color ? get_waves(constants) + (traits.two_sided ? "_2s" : "") : "");
			}
			else if (foliage)
			{
				techset = std::format("{}/lit_3_lit_alt_ta1_808800_1002000201000011_0_1_1_0_0_138f0035b_0_0_1_0_0", prefix);
			}
			else if (blend)
			{
				const auto decal = asset->cameraRegion == CAMERA_REGION_LIT_DECAL;
				prefix += vertex_color ? "c" : "";
				if (vertex_color)
				{
					asset->materialType = MTL_TYPE_WORLD_VERTCOL;
				}

				techset = std::format("{}/lit_3_lit_bad_{}_{}_1002000000000010_0_1_1_0_0_{}_0_0_{}_0_0", prefix, decal ? "tca" : "ta1",
					traits.two_sided ? "8802" : decal ? "810002" : "802", layer, decal ? 3 : 1);
			}
			else
			{
				const auto alt = opacity;
				techset = std::format("{}/lit_3_lit_{}_ta1_{}_1002000000000010_0_1_1_0_0_{}_0_0_1_0_0", prefix, alt ? "alt" : "rpl",
					traits.two_sided ? "808800" : "800800", alt ? "13830015b" : layer);
			}

			material_builder builder;
			auto* color = get_color(textures, tokens, find_constant(constants, "colorTint"), glass);
			builder.add_texture(MATERIAL_TEXTURE_LAYER_COLOR, color);
			builder.add_texture(MATERIAL_TEXTURE_LAYER_NORMAL, get_normal(textures, tokens));
			if (emissive)
			{
				builder.add_texture(MATERIAL_TEXTURE_LAYER_EMISSIVE, image_or(gfximage::derive_color(textures.emissive), "$black"));
				const auto* parms = find_constant(constants, "emissiveParams");
				const auto scale = parms ? parms[0] : 1.0f;
				builder.add_constant(MATERIAL_CONSTANT_LAYER_EMISSIVE, std::array{scale, scale, scale, 1.0f});
			}

			if (opacity)
			{
				builder.add_texture(MATERIAL_TEXTURE_LAYER_MASK, (blend || alpha_test) && !glass ? get_mask(textures, tokens, alpha_test) : reference("$white"));
			}

			builder.add_texture(MATERIAL_TEXTURE_LAYER_TINT_MASK, reference("$black"));
			if (glass)
			{
				builder.add_texture(MATERIAL_TEXTURE_LAYER_ALPHA, image_or(has_any(tokens, {"pa"}) ? gfximage::derive_transmission(textures.occlusion, 0)
					: has_any(tokens, {"p"}) ? reference("$black") : gfximage::derive_transmission(textures.color, 3), "$white"));
				builder.add_constant(MATERIAL_CONSTANT_TRANSMISSION_TINT, std::array{1.0f, 1.0f, 1.0f, 1.0f});
			}
			else if (foliage)
			{
				const auto* absorption = find_constant(constants, "absorptionScale");
				const std::array<float, 3> scale = absorption ? std::array{absorption[0], absorption[1], absorption[2]} : std::array{0.5f, 0.5f, 0.5f};
				const auto has_scatter = scale[0] > 0.0f || scale[1] > 0.0f || scale[2] > 0.0f;
				const auto* trans_source = textures.absorption ? textures.absorption : color;
				builder.add_texture(MATERIAL_TEXTURE_LAYER_ALPHA,
					has_scatter ? image_or(gfximage::derive_foliage_transmission(trans_source, scale), "$black") : color);
				builder.add_constant(MATERIAL_CONSTANT_TRANSMISSION_TINT, std::array{scale[0], scale[1], scale[2], 1.0f});
			}

			add_layer_constants(builder, 0, (opacity ? 0xFu : 0x7u) | (reveal ? MATERIAL_LAYER_BLEND_HEIGHT : 0u), get_layer_tint(reveal));
			if (const auto* uv_anim = get_uv_anim(constants))
			{
				builder.add_constant(MATERIAL_CONSTANT_UV_ANIM, std::array{uv_anim[0], uv_anim[1], 0.0f, 0.0f});
			}

			if (wave)
			{
				const auto* parms = find_constant(constants, "flagParms");
				const auto scale = foliage && parms[0] > 0.0f && parms[0] < 1.0f ? parms[0] : 1.0f;
				auto wave0 = std::array{1.5f, 0.2f, 2.5f, 1.0f};
				if (const auto* source = find_constant(constants, "flagWave0Parms"))
				{
					wave0 = {source[0], source[1], source[2], foliage ? std::min(source[3] * scale, 1.5f) : source[3]};
				}

				builder.add_constant(MATERIAL_CONSTANT_FLAG_PARMS, parms, {});
				builder.add_constant(MATERIAL_CONSTANT_FLAG_WAVE_0, wave0);
				builder.add_constant(MATERIAL_CONSTANT_FLAG_WAVE_1, std::array<float, 4>{});
				builder.add_constant(MATERIAL_CONSTANT_FLAG_WAVE_2, std::array<float, 4>{});
			}

			apply(asset, traits, techset, builder);
		}

		void restore_sky(Material* asset, const techset_traits& traits)
		{
			auto* image = static_cast<GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, asset->textureTable[0].image->name));
			std::array<std::array<float, 4>, 3> axis{{{1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}}};
			std::array<float, 4> scale{1.0f, 1.0f, 1.0f, 1.0f};
			if (asset->constantCount == 4)
			{
				for (auto i = 0u; i < axis.size(); i++)
				{
					std::ranges::copy(asset->constantTable[i].literal, axis[i].begin());
				}

				std::ranges::copy(asset->constantTable[3].literal, scale.begin());
			}

			if (!image || !gfximage::convert_cube_sky(image, axis, scale))
			{
				ZONETOOL_WARNING("material \"%s\": the sky image is not a cube map", asset->name);
			}

			material_builder builder;
			builder.add_texture(MATERIAL_TEXTURE_LAYER_COLOR, image ? image : asset->textureTable[0].image);
			apply(asset, traits, "tw/iw7_sky", builder);
		}

		void restore(Material* asset)
		{
			const auto traits = get_traits(asset);
			if (has_any(traits.tokens, {"shadowcaster", "stencil"}))
			{
				return;
			}

			for (const auto& texture : std::span(asset->textureTable, asset->textureCount))
			{
				replaced_images.emplace(texture.image->name);
			}

			if (has_any(traits.tokens, {"sky"}))
			{
				restore_sky(asset, traits);
				return;
			}

			const auto images = get_images(asset, traits);
			const auto textures = get_layer_images(images, 0);
			if (traits.prefix.empty())
			{
				material_builder builder;
				builder.add_texture(MATERIAL_TEXTURE_LAYER_COLOR, image_or(textures.color, "$white"));
				apply(asset, traits, "cust_2_2d_rpl_ta0_0_0_0_0_0", builder);
				return;
			}

			const auto constants = get_constants(asset, traits);
			const auto additive = has_any(traits.tokens, {"add"});
			if (has_any(traits.tokens, {"distortion"}))
			{
				restore_distortion(asset, traits, textures, constants);
			}
			else if (traits.layers.size() > 1 && (traits.prefix == "tw" || traits.prefix == "tb"))
			{
				restore_layered(asset, traits, images, constants);
			}
			else if (!traits.layers.empty())
			{
				restore_lit(asset, traits, images, constants);
			}
			else if (!has_any(traits.tokens, {"multiply", "replace"}) && (traits.prefix.starts_with("elc") || traits.prefix == "mo"))
			{
				if (traits.prefix == "elc")
				{
					asset->materialType = MTL_TYPE_DEFAULT;
				}

				if (additive)
				{
					restore_additive_effect(asset, traits, textures, constants);
				}
				else
				{
					restore_blend_effect(asset, traits, textures, constants);
				}
			}
			else
			{
				restore_unlit(asset, traits, textures, constants);
			}
		}
	}

	void restore_stock_layouts()
	{
		db_enum_assets(ASSET_TYPE_MATERIAL, [](void* header)
		{
			auto* asset = static_cast<Material*>(header);
			if (asset && asset->name && has_native_layout(asset) && restored_materials.emplace(asset->name).second)
			{
				restore(asset);
			}
		});

		if (!restored_materials.empty())
		{
			ZONETOOL_INFO("Restored the stock layout of %zu IW7 materials", restored_materials.size());
		}
	}

	const float* find_feather_parms(const Material* asset)
	{
		if (!is_restored(asset) || !asset->constantTable)
		{
			return nullptr;
		}

		const auto constants = std::span(asset->constantTable, asset->constantCount);
		const auto feather = std::ranges::find(constants, MATERIAL_CONSTANT_FEATHER_PARMS, &MaterialConstantDef::index);
		return feather != constants.end() ? feather->literal : nullptr;
	}

	bool is_restored(const Material* asset)
	{
		return asset && asset->name && restored_materials.contains(asset->name);
	}

	bool is_replaced(const GfxImage* asset)
	{
		return replaced_images.contains(asset->name);
	}
}
