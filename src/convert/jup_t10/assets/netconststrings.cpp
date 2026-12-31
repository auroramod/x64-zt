#include <std_include.hpp>

#include "../include.hpp"
#include "netconststrings.hpp"

namespace zonetool::jup::converter::t10::netconststrings
{
	namespace
	{
		namespace target = zonetool::t10;

		std::map<target::NetConstStringType, const NetConstStrings*> level_tables;
		std::map<target::NetConstStringType, std::set<std::string>> level_names;

		std::optional<target::NetConstStringType> convert_type(const NetConstStringType type)
		{
			switch (type)
			{
			case NETCONSTSTRINGTYPE_ANIMCLASS:
			case NETCONSTSTRINGTYPE_ACCESSORY:
			case NETCONSTSTRINGTYPE_BEM:
			case NETCONSTSTRINGTYPE_QED: // scripts that T10 links (sub_5BA7910)
				return {};
			case NETCONSTSTRINGTYPE_NMS: return target::NETCONSTSTRINGTYPE_NMS;
			case NETCONSTSTRINGTYPE_LUI: return target::NETCONSTSTRINGTYPE_LUI;
			case NETCONSTSTRINGTYPE_SUIT: return target::NETCONSTSTRINGTYPE_SUIT;
			case NETCONSTSTRINGTYPE_CAMERA: return target::NETCONSTSTRINGTYPE_CAMERA;
			case NETCONSTSTRINGTYPE_HUDOUTLINE: return target::NETCONSTSTRINGTYPE_HUDOUTLINE;
			case NETCONSTSTRINGTYPE_GESTURE: return target::NETCONSTSTRINGTYPE_GESTURE;
			case NETCONSTSTRINGTYPE_VISIONSET: return target::NETCONSTSTRINGTYPE_VISIONSET;
			case NETCONSTSTRINGTYPE_VSF: return target::NETCONSTSTRINGTYPE_VSF;
			case NETCONSTSTRINGTYPE_ATR: return target::NETCONSTSTRINGTYPE_ATR;
			case NETCONSTSTRINGTYPE_CLIENTCHARACTER: return target::NETCONSTSTRINGTYPE_CLIENTCHARACTER;
			case NETCONSTSTRINGTYPE_XANIMCURVE: return target::NETCONSTSTRINGTYPE_XANIMCURVE;
			case NETCONSTSTRINGTYPE_CINEMATICMOTION: return target::NETCONSTSTRINGTYPE_CINEMATICMOTION;
			case NETCONSTSTRINGTYPE_BLENDSPACE2D: return target::NETCONSTSTRINGTYPE_BLENDSPACE2D;
			case NETCONSTSTRINGTYPE_CAMO: return target::NETCONSTSTRINGTYPE_CAMO;
			case NETCONSTSTRINGTYPE_PLAYERANIMSET: return target::NETCONSTSTRINGTYPE_PLAYERANIMSET;
			case NETCONSTSTRINGTYPE_AITYPE: return target::NETCONSTSTRINGTYPE_AITYPE;
			case NETCONSTSTRINGTYPE_SCRIPTABLEDEF: return target::NETCONSTSTRINGTYPE_SCRIPTABLEDEF;
			case NETCONSTSTRINGTYPE_XCOMPOSITEMODEL: return target::NETCONSTSTRINGTYPE_XCOMPOSITEMODEL;
			case NETCONSTSTRINGTYPE_EXECUTION: return target::NETCONSTSTRINGTYPE_EXECUTION;
			case NETCONSTSTRINGTYPE_CARRYOBJECT: return target::NETCONSTSTRINGTYPE_CARRYOBJECT;
			case NETCONSTSTRINGTYPE_STICKER: return target::NETCONSTSTRINGTYPE_STICKER;
			case NETCONSTSTRINGTYPE_VEHICLE_CAMO: return target::NETCONSTSTRINGTYPE_VEHICLE_CAMO;
			case NETCONSTSTRINGTYPE_CUR: return target::NETCONSTSTRINGTYPE_CUR;
			case NETCONSTSTRINGTYPE_XCA: return target::NETCONSTSTRINGTYPE_XCA;
			case NETCONSTSTRINGTYPE_TRE: return target::NETCONSTSTRINGTYPE_TRE;
			case NETCONSTSTRINGTYPE_MOV: return target::NETCONSTSTRINGTYPE_MOV;
			case NETCONSTSTRINGTYPE_SEV: return target::NETCONSTSTRINGTYPE_SEV;
			case NETCONSTSTRINGTYPE_ROP: return target::NETCONSTSTRINGTYPE_ROP;
			case NETCONSTSTRINGTYPE_UNKNOWN49: return target::NETCONSTSTRINGTYPE_ECA;
			case NETCONSTSTRINGTYPE_UNKNOWN50: return target::NETCONSTSTRINGTYPE_CNV;
			case NETCONSTSTRINGTYPE_UNKNOWN51: return target::NETCONSTSTRINGTYPE_CHA;
			case NETCONSTSTRINGTYPE_UNKNOWN52: return target::NETCONSTSTRINGTYPE_GBP;
			case NETCONSTSTRINGTYPE_GPR: return target::NETCONSTSTRINGTYPE_GPR;
			case NETCONSTSTRINGTYPE_CMP: return target::NETCONSTSTRINGTYPE_CMP;
			case NETCONSTSTRINGTYPE_AID: return target::NETCONSTSTRINGTYPE_AID;
			case NETCONSTSTRINGTYPE_SBE: return target::NETCONSTSTRINGTYPE_SBE;
			case NETCONSTSTRINGTYPE_SBS: return target::NETCONSTSTRINGTYPE_SBS;
			case NETCONSTSTRINGTYPE_SBK: return target::NETCONSTSTRINGTYPE_SBK;
			case NETCONSTSTRINGTYPE_SBH: return target::NETCONSTSTRINGTYPE_SBH;
			case NETCONSTSTRINGTYPE_HWC: return target::NETCONSTSTRINGTYPE_HWC;
			case NETCONSTSTRINGTYPE_UNKNOWN61: return target::NETCONSTSTRINGTYPE_SBC;
			case NETCONSTSTRINGTYPE_UNKNOWN62: return target::NETCONSTSTRINGTYPE_MFX;
			case NETCONSTSTRINGTYPE_UNKNOWN63: return target::NETCONSTSTRINGTYPE_LUE;
			default:
				return static_cast<target::NetConstStringType>(type);
			}
		}

		bool uses_hash_list(const target::NetConstStringType type)
		{
			switch (type)
			{
			case target::NETCONSTSTRINGTYPE_IMAGE:
			case target::NETCONSTSTRINGTYPE_HEADICON:
			case target::NETCONSTSTRINGTYPE_SCRIPTABLEDEF:
			case target::NETCONSTSTRINGTYPE_SBE:
			case target::NETCONSTSTRINGTYPE_SBS:
			case target::NETCONSTSTRINGTYPE_SBH:
			case target::NETCONSTSTRINGTYPE_HBS:
			case target::NETCONSTSTRINGTYPE_UNKNOWN81:
			case target::NETCONSTSTRINGTYPE_UNKNOWN82:
			case target::NETCONSTSTRINGTYPE_UNKNOWN86:
				return true;
			default:
				return false;
			}
		}

		target::XHash level_table_name(const target::NetConstStringType type)
		{
			static const char* table_names[target::NETCONSTSTRINGTYPE_COUNT]
			{
				"ncs_mdl_level", "ncs_mat_level", "ncs_img_level", "ncs_rmb_level", "ncs_rmg_level", "ncs_veh_level",
				"hash_7beaa32b51aa7015", "ncs_loc_level", "ncs_shk_level", "ncs_tag_level", "ncs_sic_level", "ncs_hic_level",
				"ncs_obj_level", "ncs_mic_level", "ncs_wep_level", "ncs_hnt_level", "ncs_anm_level", "ncs_nms_level",
				"ncs_lui_level", "ncs_sut_level", "ncs_cam_level", "ncs_hol_level", "ncs_ges_level", "ncs_pfb_level",
				"ncs_pnv_level", "ncs_vsn_level", "ncs_vsf_level", "ncs_atr_level", "ncs_ccr_level", "ncs_xac_level",
				"ncs_cin_level", "ncs_bs2_level", "ncs_cmo_level", "ncs_pas_level", "ncs_ait_level", "ncs_sbd_level",
				"ncs_xcm_level", "ncs_exx_level", "ncs_emo_level", "ncs_cob_level", "ncs_stk_level", "ncs_vcm_level",
				"ncs_qed_level", "ncs_cur_level", "ncs_xca_level", "ncs_tre_level", "ncs_mov_level", "ncs_sev_level",
				"ncs_rop_level", "ncs_eca_level", "ncs_cnv_level", "ncs_cha_level", "ncs_wma_level", "ncs_gbp_level",
				"ncs_spr_level", "ncs_skw_level", "ncs_pla_level", "ncs_par_level", "ncs_vss_level", "ncs_gwt_level",
				"ncs_csc_level", "ncs_asc_level", "ncs_gpr_level", "ncs_cmp_level", "ncs_aid_level", "ncs_mfx_level",
				"ncs_lue_level", "ncs_con_level", "ncs_isk_level", "ncs_sbe_level", "ncs_sbs_level", "ncs_sbk_level",
				"ncs_sbh_level", "ncs_sbwc_level", "ncs_hbs_level", "ncs_hwc_level", "ncs_sbc_level", "hash_12b49bf0b84966f7",
				"hash_073fee61133e1f7d", "hash_133d618ffa24351b", "hash_289efb66646775fb", "hash_0829c163d9891d83",
				"hash_6612e020fffb828d", "hash_78af05e197faeccb", "hash_26beabc4108beed1", "hash_0afedd4d3a39b2d8",
				"hash_0e180ab191c28488",
			};

			return target::xhash_from_name(table_names[type]);
		}

		void dump_converted(target::NetConstStrings* asset)
		{
			target::net_const_strings::dump(asset);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_NET_CONST_STRINGS),
				target::get_asset_name(target::ASSET_TYPE_NET_CONST_STRINGS, asset));
		}

		void dump_table(const NetConstStrings* asset, const target::NetConstStringType type, const target::XHash name)
		{
			utils::memory::allocator allocator;
			target::NetConstStrings converted{};
			converted.name = name;
			converted.stringType = type;
			converted.sourceType = static_cast<target::NetConstStringSource>(asset->sourceType);
			converted.flags = asset->flags;
			converted.entryCount = asset->entryCount;
			converted.unknown18 = asset->unknown18;

			if (uses_hash_list(type))
			{
				converted.listType = 1;
				if (asset->entryCount)
				{
					converted.hashList = allocator.allocate_array<std::uint64_t>(asset->entryCount);
					for (auto i = 0u; i < asset->entryCount; i++)
					{
						converted.hashList[i] = target::xhash_from_name(asset->stringList[i]).value;
					}
				}
			}
			else
			{
				converted.stringList = asset->stringList;
			}

			dump_converted(&converted);
		}
	}

	void dump(NetConstStrings* asset)
	{
		const auto type = convert_type(asset->stringType);
		if (!type)
		{
			if (asset->entryCount)
			{
				ZONETOOL_WARNING("netconststrings \"%s\" type %d does not convert to T10, %u entries dropped",
					get_asset_name(ASSET_TYPE_NET_CONST_STRINGS, asset).data(), asset->stringType, asset->entryCount);
			}

			return;
		}

		if (asset->sourceType == NETCONSTSTRINGSOURCE_MAP)
		{
			level_tables[*type] = asset;
			return;
		}

		dump_table(asset, *type, target::XHash{asset->name.value});
	}

	void add_level_name(const zonetool::t10::NetConstStringType type, const std::string& name)
	{
		level_names[type].insert(name);
	}

	void dump_level_tables()
	{
		for (auto i = 0; i < target::NETCONSTSTRINGTYPE_COUNT; i++)
		{
			const auto type = static_cast<target::NetConstStringType>(i);
			const auto source = level_tables.find(type);
			NetConstStrings table{};
			if (source != level_tables.end())
			{
				table = *source->second;
			}

			table.sourceType = NETCONSTSTRINGSOURCE_MAP;

			auto names = level_names[type];
			std::vector<const char*> strings;
			if (!names.empty())
			{
				names.insert(table.stringList, table.stringList + table.entryCount);
				for (const auto& name : names)
				{
					strings.push_back(name.data());
				}

				table.stringList = strings.data();
				table.entryCount = static_cast<unsigned int>(strings.size());
			}

			dump_table(&table, type, level_table_name(type));
		}

		level_tables.clear();
		level_names.clear();
	}
}
