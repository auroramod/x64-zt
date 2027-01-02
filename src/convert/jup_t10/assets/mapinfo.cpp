#include <std_include.hpp>

#include "../include.hpp"
#include "infil.hpp"
#include "keyvaluepairs.hpp"
#include "mapinfo.hpp"
#include "material.hpp"

#include <utils/memory.hpp>

namespace zonetool::jup::converter::t10::mapinfo
{
	namespace
	{
		namespace target = zonetool::t10;

		constexpr auto stock_game_types = "war dom sd dm control koth conf gun team_gun xfire oic hq infect aon cdl_koth cdl_sd cdl_control ctf";

		std::uint32_t string_hash(const std::string_view value)
		{
			std::uint32_t hash = 0;
			for (const auto c : value)
			{
				hash = (hash * 0x1000193) ^ static_cast<std::uint8_t>(c);
			}

			return hash;
		}

		constexpr map_info_field infil_zone_fields[] = {
			{0xf3a6b238cb7ec0deull, 0x4f38d5592c2dfaabull, 5, 0x0ull},
		};

		constexpr map_info_field infil_fields[] = {
			{map_info_infil_intro, 0x801430285d3b4c56ull, 8, 0x0ull, infil_zone_fields},
			{map_info_infil_ending, 0xa5c87d50c245dc00ull, 8, 0x0ull, infil_zone_fields},
		};

		constexpr map_info_field influencer_fields[] = {
			{0x16894eebe32bb3fcull, 0x78dec659a559af8bull, 15, 0x0ull},
			{0xc103a1daef311680ull, 0xdb61b2d867472ad7ull, 8, 0x0ull},
			{0xf14f199a80750aa4ull, 0xf9c76839e1f21f2full, 8, 0x0ull},
		};

		constexpr map_info_field unknown_c87853c0_fields[] = {
			{0x7b4f6aee85fb2aa1ull, 0xd88531d3288ea8c0ull, 1, 0x0ull},
			{0xf31ad50cac43f56full, 0xacaea909bffa09c6ull, 2, 0x0ull},
			{0xf797cb8713437530ull, 0xb63e1bcf34eac369ull, 1, 0x0ull},
		};

		constexpr map_info_field callout_fields[] = {
			{0x076004bf05ef9e3cull, 0xc88de191bfae7367ull, 5, 0x0ull},
			{0x2b701987084491f0ull, 0xf3baa6ce73ef9411ull, 4, 0x0ull},
			{0xa79439ef7bfa9c2dull, 0x980f9b808520dceeull, 5, 0x0ull},
			{0xf5b6ea8c35ac1e89ull, 0xe4dfd505c0ada712ull, 2, 0x0ull},
		};

		constexpr map_info_field callout_entry_fields[] = {
			{0x39c418c11a18ad90ull, 0xe91f137d93b531c3ull, 6, 0x0ull, callout_fields},
			{0xa3652149e51b1b43ull, 0x4b7489e415c1d8bcull, 5, 0x0ull},
		};

		constexpr map_info_field unknown_f90fc091_fields[] = {
			{0x1f264da2ce6c8680ull, 0xa1a49629a4400d17ull, 3, 0x3f800000ull},
			{0x1f264ea2ce6c8833ull, 0xa1a49529a4400ae4ull, 3, 0x3f800000ull},
			{0xda4e11a2a78ed7caull, 0x2e1552294fbaa46dull, 3, 0x3f800000ull},
			{0xda4e12a2a78ed97dull, 0x2e1551294fbaa23aull, 3, 0x3f800000ull},
		};

		constexpr map_info_field t10_fields[] = {
			{0x03492908a9b4d408ull, 0x7b717fcd78be82e7ull, 15, 0x5bee68f548d88c1eull},
			{0x037a2125c6cba122ull, 0x4fb89debdad9bcb5ull, 5, 0x0ull},
			{0x05650707d453d15dull, 0x9bbd17460d9384eaull, 15, 0x332e578a052b78caull},
			{0x07ce3c470c825f75ull, 0xaf908f9f39f0bd88ull, 3, 0x3f800000ull},
			{0x0c0c9f7da7c890a6ull, 0x686a792bb5c37a4full, 15, 0x0ull},
			{0x0c72e3203b41cbffull, 0xde2b78ce80d81b80ull, 5, 0x0ull},
			{0x0c7a232382b6f421ull, 0x76f0cebd6abbc802ull, 5, 0x0ull},
			{0x16894eebe32bb3fcull, 0x78dec659a559af8bull, 15, 0x0ull},
			{0x1ad84eeec396f756ull, 0xd7e0adfd0e07292full, 5, 0x0ull},
			{0x1b1d02d96f8716e1ull, 0xa69b4e36b5be3226ull, 5, 0x0ull},
			{0x1d153c7068d3e574ull, 0xa82911671f16e9adull, 8, 0x0ull},
			{0x2b701987084491f0ull, 0xf3baa6ce73ef9411ull, 4, 0x0ull},
			{0x2db5691327100054ull, 0x0f2bccaf2c6d5c1bull, 15, 0x0ull},
			{0x31237a6e7d7acb1dull, 0x567765e036417050ull, 6, 0x0ull, infil_fields},
			{0x33a871aa5490f83cull, 0xc4f2a23f1ef5c3b1ull, 11, 0x0ull},
			{0x352cf827467668abull, 0x547e0bd79b0b3884ull, 4, 0x0ull},
			{0x36cc9fbb671e43bbull, 0x48369e164e0b3da2ull, 2, 0x0ull},
			{0x38bba62fc72a6864ull, 0xc93456f6f0a607bdull, 5, 0x0ull},
			{0x3d2ef29624b12680ull, 0xac4455b25eff6a7dull, 15, 0x0ull},
			{0x3dcfed6ecf9f2e6dull, 0xbced95105a91e936ull, 1, 0x0ull},
			{0x3f9a10efd755a13eull, 0xe362548726e32141ull, 5, 0x0ull},
			{0x40323b5cf0b18a9dull, 0x3fde108386fb555aull, 1, 0x0ull},
			{0x42e8fb4f1f5ebd10ull, 0x457e690f1fc66d6dull, 2, 0x0ull},
			{0x43def064f2c68d5cull, 0x654fe6288be9e9b1ull, 2, 0x1ull},
			{0x47991cecac86e796ull, 0xf342465a30246bdfull, 4, 0x0ull},
			{0x47991eecac86eafcull, 0xf342445a30246779ull, 4, 0x0ull},
			{0x47991fecac86ecafull, 0xf342435a30246546ull, 4, 0x0ull},
			{0x479921ecac86f015ull, 0xf342415a302460e0ull, 4, 0x0ull},
			{0x48a78c4acd610293ull, 0x6c6870743ffcf686ull, 5, 0x0ull},
			{0x4b0e6bb24717d486ull, 0x3892cf293aa418f1ull, 5, 0x0ull},
			{0x4d77e61db3f3ae4aull, 0x0a116903768253c3ull, 2, 0x0ull},
			{0x4ea86c65923ac563ull, 0x1e6d09b9c03c88b4ull, 2, 0x0ull},
			{0x4fdb9a9995a3f249ull, 0x6a26ae6cce81dabaull, 2, 0xffffffffull},
			{0x59c69f6894fef842ull, 0xfdc440dc98d4f931ull, 1, 0x0ull},
			{0x59c9d2c60dba3462ull, 0x1c598ac15f407ed1ull, 15, 0x0ull},
			{0x5a69045cab776086ull, 0xdd9c815565e80d93ull, 8, 0x0ull},
			{0x5dfa344b9e6ffc44ull, 0x265e35ec76906801ull, 15, 0x0ull},
			{0x5ea1ed6b2f5501cdull, 0x32fdad034214bb3cull, 6, 0x0ull},
			{0x5f2f3d41c971c266ull, 0x0d00b2480e8461c1ull, 5, 0x0ull},
			{0x602ad33c47e33e08ull, 0x9bee7589669e2661ull, 15, 0x0ull},
			{0x606aa488d5afbe54ull, 0x27ceb9081ce7fe53ull, 5, 0x0ull},
			{0x60857d18ad8d025eull, 0x7882715218424639ull, 5, 0x0ull},
			{0x6224748ecfe92c98ull, 0xdd8daafb54d81701ull, 5, 0x0ull},
			{0x6268775abe0c9f9eull, 0x4f0a2b09212cd39dull, 2, 0x0ull},
			{0x65e5ee22ce5ab149ull, 0x88695bdf99b567eeull, 15, 0x0ull},
			{0x6a6cc5ed33e4f2f0ull, 0x8020e5f178992c15ull, 5, 0x0ull},
			{0x6b52ef2e7f3d60c9ull, 0xa99cd1f3cc27fba6ull, 15, 0x0ull},
			{0x6d7405d7f9f957ccull, 0x6221c0c9ebbcf849ull, 1, 0x0ull},
			{0x6df01c4ac0a284aaull, 0x46981edfade6d0efull, 1, 0x0ull},
			{0x71f613b586cd7cb9ull, 0xbfdb98658efd79d0ull, 8, 0x0ull},
			{0x735bd5bf74feb08dull, 0x69affedfe031d6ceull, 1, 0x0ull},
			{0x73e49611b6003ab6ull, 0x7a22933c748b3789ull, 15, 0x22184851306ce4efull},
			{0x7480ed8ccb845537ull, 0x0cedaa17de634790ull, 5, 0x0ull},
			{0x749d89e287901f24ull, 0x128921397c49756dull, 15, 0x0ull},
			{0x74fb99ae230e2205ull, 0x41f1b762f1b937f0ull, 1, 0x0ull},
			{0x77bbe1a82d1ccaeaull, 0x5051a1153bf7de9full, 1, 0x1ull},
			{0x781c8946775eb5c0ull, 0x64edeffd6bfa21adull, 4, 0x0ull},
			{0x781c8b46775eb926ull, 0x64ededfd6bfa1d47ull, 4, 0x0ull},
			{0x781c8c46775ebad9ull, 0x64edecfd6bfa1b14ull, 4, 0x0ull},
			{0x781c8e46775ebe3full, 0x64edeafd6bfa16aeull, 4, 0x0ull},
			{0x78c7a6342764095bull, 0x678749185ce36b42ull, 5, 0x0ull},
			{0x78eb2c2f2099d912ull, 0x34b7b8141d5509bfull, 3, 0xbf800000ull},
			{0x795f4d3dd5e48ae6ull, 0x71a0ac5581707695ull, 2, 0x0ull},
			{0x79a03a7ff158062full, 0x769103c35c0b5ab2ull, 6, 0x0ull, influencer_fields},
			{0x79efa095564e790bull, 0x4a98227bf6f428baull, 8, 0x0ull},
			{0x7bd899bfbecfd121ull, 0x35594e413f590fdeull, 15, 0xea9e8ea4bef96e6ull},
			{0x7bec752a52c85930ull, 0x35ac14f5598de5f1ull, 15, 0x0ull},
			{0x7f508f05bb464d41ull, 0xca80f058eecbf8f0ull, 15, 0x0ull},
			{0x803dd71414313ae6ull, 0x1c440d266356429full, 4, 0x0ull},
			{0x803dd91414313e4cull, 0x1c440b2663563e39ull, 4, 0x0ull},
			{0x803dda1414313fffull, 0x1c440a2663563c06ull, 4, 0x0ull},
			{0x803ddc1414314365ull, 0x1c440826635637a0ull, 4, 0x0ull},
			{0x88092c7a2182e61full, 0x1c68311f25d69550ull, 15, 0x0ull},
			{0x88a2c2d7382f1cedull, 0x07717e0bb1d65454ull, 4, 0x0ull},
			{0x8a3e7aa4aa49ffffull, 0xd8623a5a9edc4f14ull, 15, 0x0ull},
			{0x8aed63dfe5400760ull, 0xd5397d32802d520full, 1, 0x0ull},
			{0x8d60a26a785a5db4ull, 0xc507716a604ea099ull, 1, 0x0ull},
			{0x8e202b67e1817513ull, 0x5c9188184fa3e88aull, 15, 0x0ull},
			{0x924adf5b1b25ecdfull, 0xa79cc04e45505d68ull, 15, 0x0ull},
			{0x9268e4463e22ffb8ull, 0x848e197413ff2749ull, 5, 0x0ull},
			{0x950b92ac28a485c2ull, 0xfc4f2a673df65c7full, 4, 0x0ull},
			{0x9c655a1ab8b5e35cull, 0x7fede6a4135c9fd7ull, 5, 0x0ull},
			{0x9d62047380a3ede9ull, 0x26c716d149b226d8ull, 5, 0x0ull},
			{0xa05edcd4ae6a4c5bull, 0xca8aadec8a3e4d78ull, 2, 0xaull},
			{0xa1ca6eac19a76ec9ull, 0x0b2d0841e5fd9076ull, 15, 0x0ull},
			{0xaa6667eca1a99050ull, 0xa543dddb545ed5f5ull, 15, 0x0ull},
			{0xad997b6829b8ef4full, 0x441f389c912865caull, 6, 0x0ull},
			{0xb02666a5d2f4d65eull, 0x59ec68674d8f856dull, 1, 0x0ull},
			{0xb2b4b38f669b995cull, 0x8f3936c359d52b7full, 4, 0x0ull},
			{0xb4f0b8988265a820ull, 0xec99b89d74e057fbull, 4, 0x0ull},
			{0xb84e9968d728e3b5ull, 0x38c8f91cc6d2630eull, 15, 0x0ull},
			{0xbafba8d3cc43f205ull, 0x6efcb4f99cc304d6ull, 4, 0x0ull},
			{0xbc37704ea25f5931ull, 0xf5d1520fa0eee59cull, 5, 0x0ull},
			{0xbcd6f9b72e27a721ull, 0x6ce5662bb95e4da0ull, 8, 0x0ull},
			{0xc3c2d724cb0161b6ull, 0x5b748cabae67ff89ull, 2, 0x0ull},
			{0xc42c3fc210098cd1ull, 0x6f9eca074418381cull, 5, 0x0ull},
			{0xc7ab62bb7f45aeeeull, 0x5f9366d434a8931dull, 1, 0x0ull},
			{0xc87853c0a63bfc1cull, 0xa7896fa31793e569ull, 6, 0x0ull, unknown_c87853c0_fields},
			{0xc8a4366214a17180ull, 0xaa4e00625dac0923ull, 8, 0x0ull},
			{0xc8f5bab2a1fa62aeull, 0xb74682718b84dabbull, 4, 0x0ull},
			{0xc8f5bcb2a1fa6614ull, 0xb74688718b84e7edull, 4, 0x0ull},
			{0xc8f5bdb2a1fa67c7ull, 0xb74687718b84e5baull, 4, 0x0ull},
			{0xc8f5bfb2a1fa6b2dull, 0xb74685718b84e154ull, 4, 0x0ull},
			{0xc9b82c32d6bac653ull, 0xe02ddf7fb8697d58ull, 1, 0x0ull},
			{0xcaa6c770cca08d8eull, 0x5499904696b2e329ull, 15, 0x0ull},
			{0xcd82faaf4b3d4139ull, 0xdf529e0faa3a1c60ull, 6, 0x0ull},
			{0xcdf8c2862d40cdcbull, 0x0ba5239e742d70b2ull, 8, 0x0ull, callout_entry_fields},
			{0xd102a38ff51a2467ull, 0xb09c117eeaa192d4ull, 15, 0x0ull},
			{0xd1abdf0e7abcd751ull, 0x97291df15e93d160ull, 8, 0x0ull},
			{0xd30b3b42c3c595cfull, 0x58e3fe167604f088ull, 15, 0x0ull},
			{0xd47563a2b72602c2ull, 0x4e3872c5ce9d2885ull, 15, 0x223351513083bbf2ull},
			{0xd5714968f736c1a4ull, 0xfc9a74f4cbb7a283ull, 15, 0x0ull},
			{0xd6c5aeb787eec0eeull, 0xa6ce5bf4bb8e1a13ull, 2, 0x0ull},
			{0xd7001dc26e64ef9cull, 0xdd9ff1b712c6ed8bull, 15, 0x3edd35c062c8fab7ull},
			{0xd7bda8fd1b934913ull, 0xda4f67bfc2ab4f50ull, 5, 0x0ull},
			{0xd7f58af8d151fae1ull, 0xe37e5b9a5a192352ull, 2, 0x2ee0ull},
			{0xd8aed1d0ceb65305ull, 0x5fe3f52b3948192cull, 15, 0x0ull},
			{0xda4e067ebf35e35bull, 0x6976fc860f15db80ull, 8, 0x0ull},
			{0xdbba7a5aa2c429e5ull, 0x07e2827ee0eaebfeull, 2, 0xc8ull},
			{0xdd46ac5675d75f84ull, 0xd2f73c6fffbd769bull, 8, 0x0ull},
			{0xdf6d881777fe6dbfull, 0x67e6048779185ffeull, 8, 0x0ull},
			{0xdfbcd98a695907c3ull, 0xf1f90f57b866e564ull, 15, 0x22184851306ce4efull},
			{0xe0f0a9d3477ec8b3ull, 0x07b882f403834d58ull, 4, 0x0ull},
			{0xe2ade38dbcdb2191ull, 0xf5ca7e769b498d6eull, 4, 0x0ull},
			{0xe3dded49b64d3ec6ull, 0xead7d860e8ec4bb9ull, 2, 0x0ull},
			{0xe587a7847d0285d9ull, 0x90efd28510e019baull, 15, 0x0ull},
			{0xe66d0a12b3641bceull, 0xb1103eba99507c7dull, 5, 0x0ull},
			{0xe73b45187f832d73ull, 0xb107f2c36ccb6854ull, 15, 0x0ull},
			{0xe77ac3c8cea9da73ull, 0x0d62c992e0da447eull, 15, 0x0ull},
			{0xea7124c3406089d6ull, 0x7b2643292d43850bull, 15, 0x0ull},
			{0xeab0181f47dc700aull, 0xfd1321b29de7ae77ull, 15, 0x0ull},
			{0xef5dfd9561819a99ull, 0x53ba99430790c622ull, 2, 0x0ull},
			{0xf0b79cea6319c5feull, 0x40f9a96793bffc3dull, 15, 0x0ull},
			{0xf0e1086e72a35987ull, 0x2ab81c768546df74ull, 5, 0x0ull},
			{0xf2ca8ecb837fb76bull, 0xc001b4c17fb4082aull, 15, 0x0ull},
			{0xf2f2c20443a73eacull, 0x66cf7f51fb74d487ull, 15, 0x0ull},
			{0xf3e81434126d8293ull, 0x3b3d5e9c999d96ecull, 5, 0x0ull},
			{0xf46f5934397f109dull, 0xfbfc31c453f1c1ecull, 2, 0x0ull},
			{0xf5a879fa25bdcccfull, 0x5e544fc46191f80cull, 4, 0x0ull},
			{0xf7824b2aab544dbbull, 0x2cbf900c178e69a8ull, 15, 0x0ull},
			{0xf90fc091cdae51bbull, 0x13fc1a51be561164ull, 6, 0x0ull, unknown_f90fc091_fields},
			{0xfa3e262a688ff332ull, 0x9d6c6551df565b43ull, 8, 0x0ull},
			{0xfa52b5700033c38aull, 0xdfeae4b8b3d59217ull, 5, 0x0ull},
			{0xfcb87ec3f1425337ull, 0xafb5a486ba3b25faull, 2, 0x0ull},
			{0xfd1cf877bb5b2589ull, 0x84588f8f97a1c0d0ull, 5, 0x0ull},
			{0xfe7d029a85a069edull, 0x7541116ec628cc98ull, 15, 0x0ull},
		};

		const ScriptBundleValue* find_value(const ScriptBundleData& data, const std::uint64_t key)
		{
			for (auto i = 0u; i < data.count; i++)
			{
				if (data.keys[i] == key)
				{
					return &data.values[i];
				}
			}

			return nullptr;
		}

		std::uint64_t source_key(const std::uint64_t key)
		{
			switch (key)
			{
			case map_info_date:
				return map_info_chyron_date;
			case map_info_location:
				return map_info_chyron_location;
			default:
				return key;
			}
		}

		class field_converter
		{
		public:
			field_converter(const MapInfo& source, std::unordered_set<std::uint64_t>& texts, utils::memory::allocator& allocator)
				: source_(source), texts_(texts), allocator_(allocator)
			{
			}

			void convert(const ScriptBundleData* source, const std::span<const map_info_field> fields, target::ScriptBundleData& result)
			{
				result.count = static_cast<unsigned int>(fields.size());
				result.keys = this->allocator_.allocate_array<std::uint64_t>(result.count);
				result.unknown8 = this->allocator_.allocate_array<std::uint64_t>(result.count);
				result.values = this->allocator_.allocate_array<target::ScriptBundleValue>(result.count);

				for (auto i = 0u; i < result.count; i++)
				{
					const auto& field = fields[i];
					result.keys[i] = field.key;
					result.unknown8[i] = field.key_1;

					const auto* original = source ? find_value(*source, source_key(field.key)) : nullptr;
					const auto has_type = original && static_cast<unsigned char>(original->type) == field.type;
					this->convert_value(has_type ? original : nullptr, field, result.values[i]);
				}
			}

		private:
			const MapInfo& source_;
			std::unordered_set<std::uint64_t>& texts_;
			utils::memory::allocator& allocator_;

			void convert_value(const ScriptBundleValue* source, const map_info_field& field, target::ScriptBundleValue& value)
			{
				value.type = static_cast<target::ScriptBundleValueType>(field.type);
				std::memcpy(value.data.raw, &field.value, sizeof(field.value));

				switch (field.type)
				{
				case target::SCRIPT_BUNDLE_VALUE_INT_1:
				case target::SCRIPT_BUNDLE_VALUE_INT_2:
				case target::SCRIPT_BUNDLE_VALUE_FLOAT:
					if (source)
					{
						std::memcpy(value.data.raw, source->data.raw, sizeof(value.data.raw));
					}
					break;
				case target::SCRIPT_BUNDLE_VALUE_LOCALIZED:
					if (source && source->data.string && source->data.string->value && *source->data.string->value)
					{
						this->set_hash(value, bare_hash(xhash_named(source->data.string->value).value));
						this->texts_.emplace(bare_hash(xhash_named(source->data.string->value).value));
					}
					break;
				case target::SCRIPT_BUNDLE_VALUE_STRING:
					value.data.string = this->allocator_.allocate<target::ScriptBundleString>();
					value.data.string->value = "";
					if (source && source->data.string && source->data.string->value)
					{
						value.data.string->value = source->data.string->value;
						std::memcpy(value.data.string->unknown8, source->data.string->unknown8, sizeof(value.data.string->unknown8));
					}
					else if (field.key == map_info_map_name && this->source_.mapName)
					{
						value.data.string->value = this->source_.mapName;
						const auto hash = string_hash(this->source_.mapName);
						std::memcpy(value.data.string->unknown8, &hash, sizeof(hash));
					}
					else if (field.key == map_info_game_types && this->source_.gameTypes)
					{
						value.data.string->value = this->source_.gameTypes;
						const auto hash = string_hash(this->source_.gameTypes);
						std::memcpy(value.data.string->unknown8, &hash, sizeof(hash));
					}
					break;
				case target::SCRIPT_BUNDLE_VALUE_OBJECT:
					value.data.object = this->allocator_.allocate<target::ScriptBundleData>();
					this->convert(source ? source->data.object : nullptr, field.children, *value.data.object);
					break;
				case target::SCRIPT_BUNDLE_VALUE_UNKNOWN8:
					value.data.unknown8 = this->allocator_.allocate<target::ScriptBundleUnknown8>();
					if (const auto& zones = infil::zones(); zones && (field.key == map_info_infil_intro || field.key == map_info_infil_ending))
					{
						this->set_infil_zone(field.key == map_info_infil_intro ? zones->intro : zones->ending, *value.data.unknown8);
					}
					else if (source && source->data.unknown8 && !field.children.empty())
					{
						this->convert_list(*source->data.unknown8, field.children, *value.data.unknown8);
					}
					break;
				default:
					if (field.key == map_info_image && this->source_.image)
					{
						this->set_hash(value, bare_hash(this->source_.image->name.value));
					}
					else if (field.key == map_info_compass)
					{
						this->set_hash(value, bare_hash(xhash_named(std::string("compass_map_") + this->source_.mapName).value));
					}
					break;
				}
			}

			void convert_list(const ScriptBundleUnknown8& source, const std::span<const map_info_field> fields, target::ScriptBundleUnknown8& result)
			{
				result.valueCount = source.valueCount;
				result.values = this->allocator_.allocate_array<target::ScriptBundleValue>(source.valueCount);
				for (auto i = 0u; i < source.valueCount; i++)
				{
					const auto& entry = source.values[i];
					result.values[i].type = target::SCRIPT_BUNDLE_VALUE_OBJECT;
					result.values[i].data.object = this->allocator_.allocate<target::ScriptBundleData>();
					this->convert(entry.type == SCRIPT_BUNDLE_VALUE_OBJECT ? entry.data.object : nullptr, fields, *result.values[i].data.object);
				}
			}

			void set_infil_zone(const std::string& zone_name, target::ScriptBundleUnknown8& result)
			{
				result.valueCount = 1;
				result.values = this->allocator_.allocate_array<target::ScriptBundleValue>(result.valueCount);
				result.values[0].type = target::SCRIPT_BUNDLE_VALUE_OBJECT;
				result.values[0].data.object = this->allocator_.allocate<target::ScriptBundleData>();
				this->convert(nullptr, infil_zone_fields, *result.values[0].data.object);

				auto& text = *result.values[0].data.object->values[0].data.string;
				text.value = this->allocator_.duplicate_string(zone_name);
				const auto hash = string_hash(zone_name);
				std::memcpy(text.unknown8, &hash, sizeof(hash));
			}

			void set_hash(target::ScriptBundleValue& value, const std::uint64_t hash)
			{
				std::memcpy(value.data.raw, &hash, sizeof(hash));
			}
		};

		void dump_text(const LocalizeEntry* source, std::unordered_set<std::uint64_t>& texts)
		{
			const auto hash = bare_hash(source->name.value);
			if (!texts.erase(hash))
			{
				return;
			}

			target::LocalizeEntry result{};
			result.name.value = hash;
			result.value = source->value;
			target::localize::dump(&result);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_LOCALIZE_ENTRY), target::asset_name_string(result.name));
			add_loading_asset(target::type_to_string(target::ASSET_TYPE_LOCALIZE_ENTRY), target::asset_name_string(result.name));
		}

		void dump_texts(std::unordered_set<std::uint64_t>& texts)
		{
			db_enum_assets(ASSET_TYPE_LOCALIZE_ENTRY, [&](void* header)
			{
				dump_text(static_cast<LocalizeEntry*>(header), texts);
			});

			const auto path = game_files::find_zone("eng_code_post_gfx");
			if (path && !texts.empty())
			{
				auto db = db_create();
				db_scope scope(*db);
				const auto zone = zonetool::jup::load_zone(*path);

				for (const auto& loaded : zone->assets)
				{
					if (!loaded.referenced && loaded.type == ASSET_TYPE_LOCALIZE_ENTRY)
					{
						dump_text(static_cast<LocalizeEntry*>(loaded.header), texts);
					}
				}
			}

			if (!texts.empty())
			{
				ZONETOOL_WARNING("%zu map info texts are not in the JUP language zone", texts.size());
			}
		}
	}

	void dump(const std::string& map_name, const bool fallback)
	{
		const auto map_hash = bare_hash(xhash_named(map_name).value);
		auto found = false;
		std::unordered_set<std::uint64_t> texts;

		const auto dump_map_info = [&](void* header)
		{
			const auto* source = static_cast<MapInfo*>(header);
			if (found || bare_hash(source->name.value) != map_hash)
			{
				return;
			}

			found = true;
			add_loading_asset(target::type_to_string(target::ASSET_TYPE_KEY_VALUE_PAIRS), keyvaluepairs::dump_zone("load_" + map_name));

			utils::memory::allocator allocator;
			auto* result = allocator.allocate<target::MapInfo>();
			result->name.value = map_hash;
			result->mapName = source->mapName;
			result->gameTypes = source->gameTypes;
			result->scriptFolder = "scripts/mp/maps";
			result->constBaselines = "mp/constbaselines";
			result->loadingImage = source->loadingImage;
			if (source->image)
			{
				result->unknown38 = name_reference<target::GfxImage>(bare_hash(source->image->name.value), allocator);
			}

			std::ranges::copy(source->unknown40, result->unknown50);
			result->unknown50[5] = 1.0f;
			result->unknown50[6] = -1.0f;
			result->unknown80 = source->unknown68;
			field_converter(*source, texts, allocator).convert(source->data.count ? &source->data : nullptr, t10_fields, result->data);

			const auto loading_image = result->loadingImage ? bare_hash(xhash_reference(result->loadingImage).value) : 0;
			const auto image = result->unknown38 ? result->unknown38->name.value : 0;
			for (const auto hash : {loading_image, image})
			{
				if (hash)
				{
					material::request_source_image(hash);
					add_loading_asset(target::type_to_string(target::ASSET_TYPE_IMAGE), xhash_name({hash}));
				}
			}

			target::map_info::dump(result);
			add_csv_row(target::type_to_string(target::ASSET_TYPE_MAPINFO), target::asset_name_string(result->name));
			add_loading_asset(target::type_to_string(target::ASSET_TYPE_MAPINFO), target::asset_name_string(result->name));
		};

		db_enum_assets(ASSET_TYPE_MAPINFO, dump_map_info);
		visit_common_assets(ASSET_TYPE_MAPINFO, [&] { return found; }, dump_map_info);

		if (!found)
		{
			if (!fallback)
			{
				return;
			}

			ZONETOOL_WARNING("the JUP zones have no map info for \"%s\", synthesizing fallback T10 MapInfo", map_name.data());
			const auto loading_image_name = "image_" + map_name + "_loading";
			const auto has_loading_image = db_find_asset(ASSET_TYPE_IMAGE, xhash_name(xhash_named(loading_image_name))) != nullptr
				|| db_find_asset(ASSET_TYPE_IMAGE, loading_image_name) != nullptr;
			MapInfo synthetic{};
			synthetic.name = xhash_named(map_name);
			synthetic.mapName = map_name.data();
			synthetic.displayName = map_name.data();
			synthetic.gameTypes = stock_game_types;
			synthetic.loadingImage = has_loading_image ? loading_image_name.data() : "";
			synthetic.unknown68 = 0xC8;

			GfxImage synthetic_image{};
			if (has_loading_image)
			{
				synthetic_image.name = xhash_named(loading_image_name);
				synthetic.image = &synthetic_image;
			}

			dump_map_info(&synthetic);
			return;
		}

		dump_texts(texts);
	}
}
