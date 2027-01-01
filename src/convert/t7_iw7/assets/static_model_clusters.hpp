#pragma once

namespace zonetool::t7
{
	namespace converter::iw7::static_model_clusters
	{
		struct posed_model
		{
			std::string name;
			unsigned int source = 0;
			std::vector<std::array<float, 12>> skin;
			bool casts_shadow = true;
			bool too_many_surfaces = false;
		};

		struct shadow_proxy
		{
			std::string name;
			std::vector<std::array<float, 3>> vertices;
			std::vector<std::uint32_t> indices;
			float origin[3]{};
			float mins[3]{};
			float maxs[3]{};
		};

		struct plan
		{
			std::vector<posed_model> posed_models;
			std::vector<unsigned int> waters;
			std::vector<unsigned int> iw7_index;
			unsigned int iw7_count = 0;
			std::vector<shadow_proxy> proxies;
			unsigned int proxy_begin = 0;
		};

		constexpr auto proxy_material = "mo/t7_shadow_proxy";

		bool keep_separate();
		void make_plan(const GfxWorld* asset, const std::string& map_name);
		void plan_world_proxies(const zonetool::iw7::GfxWorld* world, const zonetool::iw7::GfxWorldTransientZone* zone,
			const std::vector<std::uint8_t>& casters, const std::string& map_name);
		const plan& current();

		std::vector<unsigned short> remap_indices(const unsigned short* indices, unsigned int count);

		void dump_all();

		bool collides_with_world(const XModel* model);
		bool drawn(const XModel* model);

		void umbra_geometry(unsigned int iw7_index, std::vector<std::array<float, 6>>& member_bounds, std::vector<float>& vertices,
			std::vector<std::uint32_t>& indices);

		const std::vector<std::array<float, 6>>& light_probes(unsigned int iw7_index);
		bool write_probe_simplex(const XModelMesh* mesh, const float p[3], const float n[3], unsigned char out[8]);
		bool has_probe_simplex(const XModelMesh* mesh);
		std::string probe_weight_material(const std::string& material);

		std::vector<std::string> model_names();
		void clear();
	}
}
