#pragma once

#include "../include.hpp"
#include "xmodel/skeleton.hpp"

namespace zonetool::t7::converter::h1::xmodel
{
	struct part
	{
		const XModel* model;
		std::string bone; // "" is the root
		skeleton::placement place;
		skeleton::shown state = skeleton::shown::always;
	};

	struct overlay // a second surface on the surfaces of a material
	{
		const Material* below;
		std::string material;
	};

	struct additions
	{
		std::vector<part> parts;
		std::vector<overlay> overlays;
		std::set<std::string> hidden_bones; // H1 hides whole surfaces (0x658D10)
		std::map<std::string, std::set<std::string>> tag_groups; // a new bone that hides the surfaces of these bones
		std::vector<std::pair<std::string, std::string>> second_names; // a bone, the name of its copy
		std::set<std::string> taken_bones; // H1 hides a name in all models of a gun (0x2BC0A0)
		skeleton::bone_map mesh_bones;
	};

	void merge_scene_bones(const map_source& source); // H1 has 262128 bytes for the skeletons of a frame (1.15 0x343200)
	std::size_t count_scene_bones(const XModel* asset);
	std::string use(const XModel* asset, float mesh_scale = 1.0f, int digit = 0); // dumps it once, returns the H1 name
	std::string use_idle(const XModel* asset); // with the bones that its looping animations need, empty without such a model
	std::string use_with_root(const XModel* asset, float mesh_scale, const skeleton::bone_map& mesh_bones); // bone 0 is a new root, the mesh counts from bone 1
	std::vector<std::string> use_digits(const XModel* asset); // one model for each value, empty when it shows no number
	std::string use_merged(const std::string& name, const XModel* base, const additions& added);
	std::string use_attached(const std::string& name, const std::string& root, const additions& added); // on a root bone without surfaces
	void use_static_props(const clipMap_t* clip_map); // these models get their collision mesh as a level that is never drawn
	std::string find_traced(const XModel* asset); // the H1 name when it is converted with that level, else empty
	bool has_physics(const std::string& name); // a phys_collmap of that name
	std::string use_bones(const XModel* asset, const std::set<std::string>& bones, const std::string& origin_bone, const PhysPreset* preset); // a part that falls off, empty without a mesh
	void finish(const map_source& source);
	void clear();
}
