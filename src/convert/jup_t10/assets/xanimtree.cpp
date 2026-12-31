#include <std_include.hpp>

#include "../include.hpp"
#include "netconststrings.hpp"
#include "xanimtree.hpp"

#include <utils/compression.hpp>

namespace zonetool::jup::converter::t10::xanimtree
{
	namespace
	{
		namespace target = zonetool::t10;

		std::string read_text(const RawFile* asset)
		{
			if (asset->compressedLen)
			{
				return utils::compression::zlib::decompress({asset->buffer, static_cast<std::size_t>(asset->compressedLen)});
			}

			return {asset->buffer, static_cast<std::size_t>(asset->len)};
		}

		void dump_tree(const std::string& name, const RawFile* asset)
		{
			std::vector<target::XAnimTreeEntry> entries;
			std::istringstream text(read_text(asset));
			for (std::string anim; text >> anim;)
			{
				entries.emplace_back().animName = target::xhash_from_name(anim);
				if (db_find_asset(ASSET_TYPE_XANIMPARTS, xhash_name(xhash(anim))))
				{
					netconststrings::add_level_name(target::NETCONSTSTRINGTYPE_ANIM, anim);
				}
			}

			target::XAnimTree converted{};
			converted.name = target::xhash_from_name(name);
			converted.entryCount = static_cast<unsigned int>(entries.size());
			converted.entries = entries.data();

			target::xanim_tree::dump(&converted);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_XANIMTREE), target::get_asset_name(target::ASSET_TYPE_XANIMTREE, &converted));
		}
	}

	void dump_level_trees(const NetConstStrings* asset)
	{
		if (asset->stringType != NETCONSTSTRINGTYPE_ATR || asset->sourceType != NETCONSTSTRINGSOURCE_MAP)
		{
			return;
		}

		for (auto i = 0u; i < asset->entryCount; i++)
		{
			const std::string name = asset->stringList[i];
			const auto* file = static_cast<const RawFile*>(db_find_asset(ASSET_TYPE_RAWFILE, xhash_name(xhash("animtrees/" + name + ".atr"))));
			if (!file || !file->buffer)
			{
				ZONETOOL_WARNING("animtree \"%s\" has no .atr file, T10 cannot link its script anims", name.data());
				continue;
			}

			dump_tree(name, file);
		}
	}
}
