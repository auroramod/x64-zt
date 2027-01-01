#pragma once

#include "../gfxworld.hpp"
#include "light_scene.hpp"

namespace zonetool::t7::converter::h1::world_light
{
	struct probe_source
	{
		unsigned int volume;
		unsigned int index; // 0: global probe of the sun volume
		const GfxReflectionProbe* probe;
	};

	struct probe_mix // stands where BO3 fades from one probe to the next
	{
		unsigned char first;
		unsigned char second;
		float share; // of the second
		vector3 position;
	};

	using fade_plane = std::array<float, 4>; // normal and offset, 0 to 1 in the fade

	class probe_lookup
	{
	public:
		probe_lookup(const map_source& source, const light_scene& scene);

		const std::vector<probe_source>& probes() const;
		std::vector<std::pair<unsigned int, unsigned int>> sources_of(unsigned char probe) const; // sun volume, T7 probe
		unsigned char find(const vector3& position) const;
		bool reaches(unsigned char probe, const vector3& position) const;
		std::optional<probe_mix> find_mix(const vector3& position) const;
		std::optional<std::vector<fade_plane>> find_planes(unsigned char probe, std::span<const vector3> positions) const; // their product is the weight there

	private:
		void sort_by_rank();

		const GfxWorld* world_;
		const light_scene& scene_;
		std::vector<probe_source> probes_;
		std::map<std::pair<unsigned int, unsigned int>, unsigned char> index_of_; // sun volume, T7 probe
	};

	namespace reflection_probes
	{
		void split_fades(gfxworld::world_build& build, const probe_lookup& lookup);
		void build(gfxworld::world_build& build, const light_scene& scene, const probe_lookup& lookup);
	}
}
