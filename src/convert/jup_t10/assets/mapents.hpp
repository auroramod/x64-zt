#pragma once

namespace zonetool::jup::converter::t10::mapents
{
	std::optional<std::array<float, 3>> worldspawn_vector(const MapEnts* asset, std::string_view key);
	void dump(MapEnts* asset);
	void dump(MapEntsTrZone* asset);
	void dump(MapEdgeList* asset);
	void dump(ScriptableDef* asset);
	void dump(SndAsset* asset);
	void dump(SndBank* asset);
	void dump(SndBankTransient* asset);
	void request_sound_alias(std::uint64_t alias);
	void request_sound_bank(std::string_view name);
	void dump_sound_banks();
	zonetool::t10::SpatialPartition_Tree* convert_spatial_tree(const SpatialPartition_Tree* tree, utils::memory::allocator& allocator);
}
