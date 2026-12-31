#include <std_include.hpp>

#include "../include.hpp"
#include "gfximage.hpp"
#include "mapinfo.hpp"

#include <iw8/zone/loader.hpp>
#include <io/game_files.hpp>

#include <utils/memory.hpp>
#include <utils/string.hpp>

namespace zonetool::iw8::converter::iw9::mapinfo
{
	namespace
	{
		namespace target = zonetool::iw9;

		constexpr auto stock_game_types = "conf ctf cyber ko dd dm dom grind grnd gun hq hvt infect koth oic rugby sd siege tdef tjugg war rescue control";

		constexpr map_info_field iw9_fields[] = {
			{0x03492908a9b4d408ull, 0x55a6b82843503e54ull, 5, 13},
			{0x05650707d453d15dull, 0x7d9fcf9bd0c2a739ull, 5, 14},
			{0x14316bc4dcb84286ull, 0x00dcf951dfa3d59aull, 5, -1},
			{0x2b701987084491f0ull, 0x2078dc99d4296ca4ull, 4, 24},
			{0x36cc9fbb671e43bbull, 0x7904c5a1f94b3e9full, 2, 44},
			{0x387a4b1320961261ull, 0xe8c3588da660f86dull, 1, -1},
			{0x38bba62fc72a6864ull, 0x8b69c8d5076f9b30ull, 5, -1, stock_game_types},
			{0x3d2ef29624b12680ull, 0xe2a96942c36f7d7cull, 5, 18},
			{0x40323b5cf0b18a9dull, 0xc91d79300405ccc9ull, 1, -1},
			{0x42e8fb4f1f5ebd10ull, 0x7b990aa92767b74cull, 2, 42},
			{0x47991cecac86e796ull, 0x589e0c2e2afab4eaull, 4, -1},
			{0x47991decac86e949ull, 0x589e0d2e2afab71dull, 4, -1},
			{0x47991eecac86eafcull, 0x589e062e2afaa7b8ull, 4, -1},
			{0x47991fecac86ecafull, 0x589e072e2afaa9ebull, 4, -1},
			{0x4d77e61db3f3ae4aull, 0xb3463b0b517e8576ull, 2, 43},
			{0x4ea86c65923ac563ull, 0xc4348be9634fdd97ull, 2, -1},
			{0x5f2f3d41c971c266ull, 0xdd5f1ceda1154582ull, 5, -1},
			{0x73e49611b6003ab6ull, 0xdd123f8d490e1edaull, 5, 11},
			{0x781c8946775eb5c0ull, 0x5894534295ca8374ull, 4, -1, "_axis_1"},
			{0x781c8b46775eb926ull, 0x5894554295ca87daull, 4, -1, "_axis_3"},
			{0x781c8c46775ebad9ull, 0x5894564295ca8a0dull, 4, -1, "_axis_2"},
			{0x781c8e46775ebe3full, 0x5894504295ca7cdbull, 4, -1, "_axis_4"},
			{0x7bd899bfbecfd121ull, 0x43e060f09bf639b5ull, 5, 10},
			{0x803dd71414313ae6ull, 0xa4002cf448833e5aull, 4, -1, "_allies_4"},
			{0x803dd91414313e4cull, 0xa40026f448833128ull, 4, -1, "_allies_2"},
			{0x803dda1414313fffull, 0xa40027f44883335bull, 4, -1, "_allies_3"},
			{0x803ddc1414314365ull, 0xa40029f4488337c1ull, 4, -1, "_allies_1"},
			{0x86efb97a4851033cull, 0x89850130a4dd3458ull, 4, -1},
			{0x8aed63dfe5400760ull, 0x95439b09d4d1900cull, 1, -1},
			{0x8d60a26a785a5db4ull, 0xebdcd36eb8604a20ull, 1, -1},
			{0x9c655a1ab8b5e35cull, 0xedda804832ae06c8ull, 5, -1},
			{0xada421cbcaf9d723ull, 0xdb88791a65ed2067ull, 5, -1},
			{0xc3c2d724cb0161b6ull, 0xa1bbe1ff6e075242ull, 2, -1},
			{0xd47563a2b72602c2ull, 0x8112676ea3c4f98eull, 5, 15},
			{0xd6c5aeb787eec0eeull, 0xbd25f7755136fe5aull, 2, -1},
			{0xd7001dc26e64ef9cull, 0xc827d3b5f8946540ull, 5, 16},
			{0xdfbcd98a695907c3ull, 0x8141b672d3a01417ull, 5, 12},
			{0xe8b7f7786fc2c645ull, 0xa849af145484a601ull, 4, -1},
			{0xf0e1086e72a35987ull, 0xa97f3c237a6b58abull, 5, 22},
			{0xf2f2c20443a73eacull, 0x457741770976f0d0ull, 13, -1},
			{0xf46f5934397f109dull, 0xf2857e6cba8a7c81ull, 2, 41},
			{0xf5a879fa25bdcccfull, 0x0d0414fbb847802bull, 4, -1},
			{0xfa52b5700033c38aull, 0xe27d1a769ce1ca2eull, 5, 0},
			{0xfcb87ec3f1425337ull, 0x2e5d05f456027a13ull, 2, 45},
		};

		class map_row
		{
		public:
			map_row(const StringTable& table, const int row)
				: table_(table), row_(row)
			{
			}

			const char* text(const int column) const
			{
				if (column < 0 || column >= this->table_.columnCount)
				{
					return "";
				}

				const auto* value = this->table_.strings[this->table_.cellIndices[this->row_ * this->table_.columnCount + column]];
				return value ? value : "";
			}

			int integer(const int column) const
			{
				return std::atoi(this->text(column));
			}

			float number(const int column) const
			{
				return static_cast<float>(std::atof(this->text(column)));
			}

		private:
			const StringTable& table_;
			int row_;
		};

		std::optional<map_row> find_row(const std::string& map_name)
		{
			const auto* table = static_cast<const StringTable*>(db_find_asset(ASSET_TYPE_STRINGTABLE, "mp/mapinfo.csv"));
			for (auto i = 0; table && i < table->rowCount; i++)
			{
				const map_row row(*table, i);
				if (map_name == row.text(0))
				{
					return row;
				}
			}

			return {};
		}

		std::optional<map_row> find_fallback_row()
		{
			if (const auto row = find_row("mp_rust"))
			{
				return row;
			}

			const auto* table = static_cast<const StringTable*>(db_find_asset(ASSET_TYPE_STRINGTABLE, "mp/mapinfo.csv"));
			if (table && table->rowCount > 0)
			{
				return map_row(*table, 0);
			}

			return {};
		}

		std::string resolve_loading_image(const std::string& map_name, const std::optional<map_row>& row, const bool is_fallback)
		{
			if (!is_fallback && row)
			{
				return row->text(loading_image_column);
			}

			const auto preferred = "image_" + map_name + "_loading";
			if (db_find_asset(ASSET_TYPE_IMAGE, preferred))
			{
				return preferred;
			}

			if (row)
			{
				const auto* candidate = row->text(loading_image_column);
				if (candidate && *candidate && db_find_asset(ASSET_TYPE_IMAGE, candidate))
				{
					return candidate;
				}
			}

			return {};
		}

		void dump_texts(std::unordered_set<std::string>& names)
		{
			const auto dump_text = [&names](const LocalizeEntry* source)
			{
				if (!names.erase(utils::string::to_lower(source->name)))
				{
					return;
				}

				std::string text = source->value ? source->value : "";
				if (utils::string::to_lower(source->name).starts_with("mp_chyron/") && text.ends_with(':'))
				{
					text.pop_back();
				}

				target::LocalizeEntry result{};
				result.name = target::xhash_named(source->name);
				result.value = text.data();
				target::localize::dump(&result);
				add_csv_row("localize", target::get_asset_name(target::ASSET_TYPE_LOCALIZE_ENTRY, &result));
				add_loading_asset("localize", target::get_asset_name(target::ASSET_TYPE_LOCALIZE_ENTRY, &result));
			};

			db_enum_assets(ASSET_TYPE_LOCALIZE_ENTRY, [&](void* header)
			{
				dump_text(static_cast<const LocalizeEntry*>(header));
			});

			const auto path = names.empty() ? std::nullopt : game_files::find_zone("english/eng_code_post_gfx");
			if (!path)
			{
				return;
			}

			const auto database = db_create();
			const db_scope scope(*database);
			const auto zone = zonetool::iw8::load_zone(*path);
			for (const auto& loaded : zone->assets)
			{
				if (!loaded.referenced && loaded.type == ASSET_TYPE_LOCALIZE_ENTRY)
				{
					dump_text(static_cast<const LocalizeEntry*>(loaded.header));
				}
			}
		}

		class bundle_builder
		{
		public:
			bundle_builder(const std::optional<map_row>& row, const std::string& map_name, const std::string& loading_image, const bool is_fallback)
				: row_(row), map_name_(map_name), loading_image_(loading_image), is_fallback_(is_fallback)
			{
			}

			void add(const map_info_field& field)
			{
				auto& entry = this->entries_.emplace_back();
				const std::uint64_t keys[]{field.key, field.key_1};
				std::memcpy(entry.key, keys, sizeof(entry.key));
				entry.value.type = static_cast<target::ScriptBundleValueType>(field.type);

				std::int64_t value = 0;
				switch (entry.value.type)
				{
				case target::SCRIPT_BUNDLE_VALUE_INT:
					value = this->row_ ? this->row_->integer(field.column) : 0;
					break;
				case target::SCRIPT_BUNDLE_VALUE_LOCALIZED:
					value = this->add_text(field.text
						? "MP_CHYRON/" + utils::string::to_upper(this->map_name_ + field.text)
						: this->row_ ? this->row_->text(field.column) : "");
					break;
				case target::SCRIPT_BUNDLE_VALUE_STRING:
					if (field.text)
					{
						value = this->add_string(field.text);
					}
					else if (this->is_fallback_ && (field.column == 0 || field.column == 1))
					{
						value = this->add_string(this->map_name_);
					}
					else if (this->is_fallback_ && field.column == loading_image_column)
					{
						value = this->add_string(this->loading_image_);
					}
					else
					{
						value = this->add_string(this->row_ ? this->row_->text(field.column) : "");
					}
					break;
				case target::SCRIPT_BUNDLE_VALUE_HASH:
					value = this->loading_image_.empty() ? 0 : static_cast<std::int64_t>(target::xhash_named(this->loading_image_).value);
					break;
				default:
					break;
				}

				std::memcpy(entry.value.u.raw, &value, sizeof(value));
			}

			void finish(target::ScriptBundleData& data)
			{
				data.bufferSize = static_cast<int>(this->pool_.size());
				data.buffer = this->pool_.data();
				data.root.entryCount = static_cast<unsigned int>(this->entries_.size());
				data.root.entries = this->entries_.data();
			}

			std::unordered_set<std::string>& texts()
			{
				return this->texts_;
			}

		private:
			std::optional<map_row> row_;
			const std::string& map_name_;
			const std::string& loading_image_;
			bool is_fallback_;
			std::string pool_ = std::string(1, '\0');
			std::vector<target::ScriptBundleObjectEntry> entries_;
			std::unordered_set<std::string> texts_;

			std::int64_t add_string(const std::string& value)
			{
				if (value.empty())
				{
					return 0;
				}

				const auto offset = this->pool_.size();
				this->pool_.append(value.data(), value.size() + 1);
				return static_cast<std::int64_t>(offset);
			}

			std::int64_t add_text(const std::string& name)
			{
				if (!name.empty())
				{
					this->texts_.emplace(utils::string::to_lower(name));
				}

				return this->add_string(name);
			}
		};
	}

	void dump(const std::string& map_name, const bool fallback)
	{
		const auto exact_row = find_row(map_name);
		const auto is_fallback = !exact_row;
		if (is_fallback && !fallback)
		{
			return;
		}

		const auto row = is_fallback ? find_fallback_row() : exact_row;

		const auto loading_image_name = resolve_loading_image(map_name, row, is_fallback);
		bundle_builder bundle(row, map_name, loading_image_name, is_fallback);
		for (const auto& field : iw9_fields)
		{
			bundle.add(field);
		}

		target::GfxImage image{};
		if (!loading_image_name.empty())
		{
			image.name = target::xhash_named(loading_image_name);
		}

		target::MapInfo result{};
		result.name = target::xhash_named(map_name);
		result.mapName = map_name.data();
		result.displayName = is_fallback || !row ? map_name.data() : row->text(1);
		result.gameTypes = stock_game_types;
		result.loadingImage = loading_image_name.data();
		result.image = !loading_image_name.empty() ? &image : nullptr;
		for (auto i = 0; row && i < static_cast<int>(std::size(result.unknown40)); i++)
		{
			result.unknown40[i] = row->number(36 + i);
		}

		for (auto i = 0; row && i < static_cast<int>(std::size(result.unknown54)); i++)
		{
			result.unknown54[i] = row->integer(41 + i);
		}

		result.unknown68 = 1;
		bundle.finish(result.data);

		target::map_info::dump(&result);
		add_csv_row(target::type_to_string(target::ASSET_TYPE_MAPINFO), target::get_asset_name(target::ASSET_TYPE_MAPINFO, &result));
		add_loading_asset(target::type_to_string(target::ASSET_TYPE_MAPINFO), target::get_asset_name(target::ASSET_TYPE_MAPINFO, &result));

		if (!loading_image_name.empty())
		{
			if (auto* loading_image = static_cast<GfxImage*>(db_find_asset(ASSET_TYPE_IMAGE, result.loadingImage)))
			{
				gfximage::dump(loading_image);
				add_loading_asset("image", target::xhash_name(image.name));
			}
		}

		dump_texts(bundle.texts());
		for (const auto& name : bundle.texts())
		{
			ZONETOOL_WARNING("map info text \"%s\" is not in the IW8 language zones", name.data());
		}
	}
}
