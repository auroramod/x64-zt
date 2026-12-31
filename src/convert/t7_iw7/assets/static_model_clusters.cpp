#include <std_include.hpp>
#include "../include.hpp"
#include "static_model_clusters.hpp"
#include "../map_common.hpp"

#include "gfximage.hpp"
#include "material.hpp"
#include "world_material.hpp"
#include "world_material_bake.hpp"
#include "world_techset_donors.hpp"
#include "water_layers.hpp"
#include "xmodel.hpp"
#include "xmodel_mesh.hpp"
#include "../parallel.hpp"

#include <iw7/assets/xmodel.hpp>
#include <iw7/assets/xsurface.hpp>

#include <utils/flags.hpp>
#include <utils/string.hpp>

namespace zonetool::t7
{
	namespace converter::iw7::static_model_clusters
	{
		namespace
		{
			constexpr float max_world_collision_radius = 256.0f;
			constexpr std::size_t max_surfaces = 16; // IW7 XSurface counts are 16-bit; a LOD of more than 16 surfaces breaks the static model draw
			constexpr std::size_t max_vertices = 0xFFFF;

			constexpr unsigned short t7_smodel_no_shadow = 0x1;

			constexpr std::size_t max_proxies = 256; // XModel pool: 6816 (0x141466290)
			constexpr auto proxy_techset = "mo_shadowcaster";

			plan current_plan;
			const GfxWorld* planned_world = nullptr;

			std::unordered_set<const XModel*> placed_single;
			std::unordered_set<const XModel*> own_collision;

			std::string material_file_name(std::string name)
			{
				std::ranges::replace(name, '*', '_');
				return name;
			}

			bool copy_material(const std::string& material, const std::string& copy, const std::function<bool(ordered_json&)>& edit)
			{
				const auto root = filesystem::get_dump_path();
				const auto read = [&](const std::string& path, std::string& out)
				{
					std::ifstream in(root + path, std::ios::binary);
					if (!in)
					{
						return false;
					}
					out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
					return true;
				};
				const auto write = [](const std::string& path, const std::string& data)
				{
					filesystem::file file(path);
					file.open("wb");
					if (!file.get_fp())
					{
						ZONETOOL_FATAL("shadow proxies: could not write %s", path.data());
					}
					file.write(data.data(), data.size(), 1);
					file.close();
				};

				const auto from = material_file_name(material), to = material_file_name(copy);
				std::string text;
				if (!read("materials\\" + from + ".json", text))
				{
					return false;
				}
				auto j = ordered_json::parse(text);
				const auto techset = j["techniqueSet->name"].get<std::string>();
				if (!edit(j))
				{
					return false;
				}
				const auto copy_techset = j["techniqueSet->name"].get<std::string>();
				write("materials\\" + to + ".json", j.dump(4));
				for (const auto* file : { "state\\%s\\%s.stateinfo", "state\\%s\\%s.statebits", "state\\%s\\%s.statebitsmap",
					"constantbuffer\\%s\\%s.cbi", "constantbuffer\\%s\\%s.cbt" })
				{
					std::string data;
					if (read("techsets\\" + std::string(utils::string::va(file, techset.data(), from.data())), data))
					{
						write("techsets\\" + std::string(utils::string::va(file, copy_techset.data(), to.data())), data);
					}
				}
				return true;
			}

			bool use_probe_weights(ordered_json& j)
			{
				const auto techset = j["techniqueSet->name"].get<std::string>();
				const auto vertex_colour = techset.starts_with("mco_");
				if (!vertex_colour && !techset.starts_with("mo_"))
				{
					return false;
				}
				const auto weighted = (vertex_colour ? "mcopw" : "mopw") + techset.substr(techset.find('_'));
				if (!map::is_stock_techset(weighted))
				{
					return false;
				}
				j["techniqueSet->name"] = weighted;
				j["materialType"] = vertex_colour ? 40 : 37; // mcopw, mopw
				return true;
			}

			std::unordered_map<std::string, std::string> probe_weight_names;

			struct model_info
			{
				bool eligible = false;
				unsigned int lods = 0;
				std::vector<std::pair<XModelMesh*, std::vector<const Material*>>> meshes;
			};

			model_info inspect(const XModel* model)
			{
				model_info info{};
				if (!model || !model->name || model->name[0] == '*')
				{
					return info;
				}
				info.lods = xmodel::lod_count(model);
				info.meshes = xmodel::lod_meshes(model);
				if (!info.lods || info.meshes.size() != info.lods)
				{
					return info;
				}
				for (const auto& [mesh, materials] : info.meshes)
				{
					if (mesh->numSurfs > max_surfaces || !xmodel_mesh::rigid_with_data(mesh))
					{
						return info;
					}
				}
				info.eligible = true;
				return info;
			}

			float determinant(const float (*axis)[3])
			{
				return axis[0][0] * (axis[1][1] * axis[2][2] - axis[1][2] * axis[2][1])
					- axis[0][1] * (axis[1][0] * axis[2][2] - axis[1][2] * axis[2][0])
					+ axis[0][2] * (axis[1][0] * axis[2][1] - axis[1][1] * axis[2][0]);
			}

			std::unordered_map<const XModel*, model_info> model_infos;

			using matrix34 = std::array<float, 12>;

			matrix34 base_matrix(const DObjAnimMat& m)
			{
				auto q = std::array<float, 4>{ m.quat[0], m.quat[1], m.quat[2], m.quat[3] };
				const auto len = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
				for (auto& c : q)
				{
					c = len > 0.0f ? c / len : 0.0f;
				}
				const auto x = q[0], y = q[1], z = q[2], w = q[3];
				return { 1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), m.trans[0],
					2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), m.trans[1],
					2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), m.trans[2] };
			}

			matrix34 inverse_rigid(const matrix34& m)
			{
				matrix34 out{};
				for (auto r = 0; r < 3; r++)
				{
					for (auto c = 0; c < 3; c++)
					{
						out[r * 4 + c] = m[c * 4 + r];
					}
					out[r * 4 + 3] = -(out[r * 4 + 0] * m[3] + out[r * 4 + 1] * m[7] + out[r * 4 + 2] * m[11]);
				}
				return out;
			}

			matrix34 multiply(const matrix34& a, const matrix34& b)
			{
				matrix34 out{};
				for (auto r = 0; r < 3; r++)
				{
					for (auto c = 0; c < 4; c++)
					{
						out[r * 4 + c] = a[r * 4 + 0] * b[0 * 4 + c] + a[r * 4 + 1] * b[1 * 4 + c] + a[r * 4 + 2] * b[2 * 4 + c]
							+ (c == 3 ? a[r * 4 + 3] : 0.0f);
					}
				}
				return out;
			}

			std::vector<matrix34> posed_skin(const GfxStaticModelDrawInst& src, float& vertex_error, float& bone_error)
			{
				const auto* model = src.model;
				const auto bones = src.numPosedBones;
				vertex_error = bone_error = FLT_MAX;
				if (!bones || !src.posedBones || !model->baseMat || bones > static_cast<unsigned int>(model->numBones + model->numCosmeticBones))
				{
					return {};
				}
				std::vector<matrix34> skin(bones);
				for (auto b = 0u; b < bones; b++)
				{
					const auto* f = &src.posedBones[b].m[0][0];
					skin[b] = { f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], f[10], f[11] };
				}
				const auto meshes = xmodel::lod_meshes(model);
				if (meshes.empty())
				{
					return {};
				}
				const auto place = [&](const float* p, float* mins, float* maxs)
				{
					for (auto c = 0; c < 3; c++)
					{
						const auto w = src.placement.origin[c] + src.placement.scale * (p[0] * src.placement.axis[0][c]
							+ p[1] * src.placement.axis[1][c] + p[2] * src.placement.axis[2][c]);
						mins[c] = std::min(mins[c], w);
						maxs[c] = std::max(maxs[c], w);
					}
				};
				const auto off = [&](const float* mins, const float* maxs)
				{
					auto e = 0.0f;
					for (auto c = 0; c < 3; c++)
					{
						e = std::max({ e, std::fabs(mins[c] - src.mins[c]), std::fabs(maxs[c] - src.maxs[c]) });
					}
					return e;
				};
				float mins[3] = { FLT_MAX, FLT_MAX, FLT_MAX }, maxs[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
				auto valid = true;
				xmodel_mesh::for_each_vertex(meshes.front().first, [&](const float* xyz, const xmodel_mesh::vertex_bones& v)
				{
					float p[3] = { 0, 0, 0 };
					for (auto k = 0u; k < v.count; k++)
					{
						if (v.bone[k] >= bones)
						{
							valid = false;
							return;
						}
						const auto& m = skin[v.bone[k]];
						for (auto r = 0; r < 3; r++)
						{
							p[r] += v.weight[k] * (m[r * 4] * xyz[0] + m[r * 4 + 1] * xyz[1] + m[r * 4 + 2] * xyz[2] + m[r * 4 + 3]);
						}
					}
					place(p, mins, maxs);
				});
				if (!valid)
				{
					return {};
				}
				vertex_error = off(mins, maxs);
				float bmins[3] = { FLT_MAX, FLT_MAX, FLT_MAX }, bmaxs[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
				for (auto b = 0u; b < bones; b++)
				{
					const auto bind = base_matrix(model->baseMat[b]);
					const auto posed = multiply(skin[b], bind);
					const float p[3] = { posed[3], posed[7], posed[11] };
					place(p, bmins, bmaxs);
				}
				bone_error = off(bmins, bmaxs);
				return skin;
			}
		}

		bool keep_separate()
		{
			static const auto separate = utils::flags::has_flag("separate_static_models");
			return separate;
		}

		void make_plan(const GfxWorld* asset, const std::string& map_name)
		{
			clear();
			planned_world = asset;
			const auto count = asset->dpvs.smodelCount;
			auto& p = current_plan;
			p.iw7_index.assign(count, 0);

			std::vector<char> single(count, 0);
			auto next = 0u, posed = 0u, posed_unmatched = 0u, scripted = 0u;
			std::vector<float> posed_vertex_error, posed_bone_error;
			for (auto i = 0u; i < count; i++)
			{
				const auto& src = asset->dpvs.smodelDrawInsts[i];
				auto [it, added] = model_infos.try_emplace(src.model);
				if (added)
				{
					it->second = inspect(src.model);
				}
				const auto& info = it->second;
				const auto is_posed = src.numPosedBones || src.posedBones;
				const auto is_scripted = src.targetname || src.hidden || src.sanim;
				if (is_posed)
				{
					posed++;
					float vertex_error = 0.0f, bone_error = 0.0f;
					auto skin = posed_skin(src, vertex_error, bone_error);
					if (!skin.empty() && !is_scripted)
					{
						posed_vertex_error.push_back(vertex_error);
						posed_bone_error.push_back(bone_error);
						auto& model = p.posed_models.emplace_back();
						model.name = utils::string::va("t7_posed_%s_%zu", map_name.data(), p.posed_models.size() - 1);
						model.source = i;
						model.casts_shadow = !(src.flags & t7_smodel_no_shadow);
						model.skin = std::move(skin);
						for (const auto& [mesh, mats] : info.meshes)
						{
							const std::unordered_set<const Material*> distinct(mats.begin(), mats.end());
							model.too_many_surfaces = model.too_many_surfaces || distinct.size() > max_surfaces;
						}
						continue;
					}
					posed_unmatched++;
					ZONETOOL_WARNING("static model %u (%s, %u posed bones): %s; drawn in its bind pose", i, src.model->name, src.numPosedBones,
						skin.empty() ? "its vertices name bones past its pose" : "a script names it");
				}
				else if (is_scripted)
				{
					scripted++;
				}
				else if (!keep_separate() && info.eligible && !info.meshes[0].second.empty() && std::ranges::all_of(info.meshes[0].second, water_layers::layered))
				{
					p.waters.push_back(i);
					p.iw7_index[i] = ~0u;
					continue;
				}

				single[i] = 1;
				p.iw7_index[i] = next++;
				placed_single.insert(src.model);
				if (is_posed || is_scripted || !info.eligible || src.model->radius * src.placement.scale > max_world_collision_radius
					|| determinant(src.placement.axis) <= 0.0f)
				{
					own_collision.insert(src.model);
				}
			}

			if (option("atlas_report"))
			{
				std::vector<const Material*> materials;
				std::unordered_map<const Material*, world_material::surface_usage> used;
				std::unordered_set<const XModel*> seen_models;
				for (auto i = 0u; i < count; i++)
				{
					const auto* model = asset->dpvs.smodelDrawInsts[i].model;
					if (!model || !seen_models.insert(model).second)
					{
						continue;
					}
					for (const auto& [mesh, mats] : xmodel::lod_meshes(model))
					{
						const auto usage = xmodel_mesh::surface_usage(mesh);
						for (auto s = 0u; s < mats.size() && s < usage.size(); s++)
						{
							if (!mats[s])
							{
								continue;
							}
							auto [it, added] = used.try_emplace(mats[s]);
							if (added)
							{
								materials.push_back(mats[s]);
							}
							it->second.add(usage[s]);
						}
					}
				}
				for (const auto& [why, names] : world_material::atlas_report(materials, used))
				{
					std::string some;
					for (auto k = 0u; k < names.size() && k < 12; k++)
					{
						some += " " + names[k];
					}
					ZONETOOL_INFO("atlas report: %s: %zu materials;%s", why.data(), names.size(), some.data());
				}
				std::fflush(stdout);
				std::exit(0);
			}

			if (!posed_bone_error.empty())
			{
				const auto median = [](std::vector<float> v)
				{
					std::ranges::sort(v);
					return v[v.size() / 2];
				};
				ZONETOOL_INFO("static models: %zu posed static models against BO3's bounds: posed bones off by median %g max %g "
					"units, posed vertices by median %g max %g", posed_bone_error.size(), median(posed_bone_error),
					*std::ranges::max_element(posed_bone_error), median(posed_vertex_error), *std::ranges::max_element(posed_vertex_error));
			}

			for (auto k = 0u; k < p.posed_models.size(); k++)
			{
				p.iw7_index[p.posed_models[k].source] = next + k;
			}
			p.iw7_count = next + static_cast<unsigned int>(p.posed_models.size());
			p.proxy_begin = p.iw7_count;
			if (p.iw7_count > 0xFFFF)
			{
				ZONETOOL_FATAL("static models: %u IW7 static models do not fit IW7's 16-bit static model indices", p.iw7_count);
			}

			{
				using order_key = std::tuple<unsigned char, unsigned char, std::string, std::string>; // out-of-order material surfaces wait in a 256 entry list (0x140DCE680, warning 25)
				std::unordered_map<const Material*, order_key> order_of;
				const auto order = [&](const Material* material) -> const order_key&
				{
					auto found = order_of.find(material);
					if (found == order_of.end())
					{
						found = order_of.emplace(material, world_material::model_draw_order(material)).first;
					}
					return found->second;
				};
				struct entry
				{
					order_key key;
					const XModel* model = nullptr;
					unsigned int index = 0;
				};
				std::vector<entry> entries(p.iw7_count);
				for (auto i = 0u; i < count; i++)
				{
					if (!single[i])
					{
						continue;
					}
					auto& e = entries[p.iw7_index[i]];
					e.model = asset->dpvs.smodelDrawInsts[i].model;
					e.index = p.iw7_index[i];
					const auto meshes = xmodel::lod_meshes(e.model);
					if (!meshes.empty() && !meshes.front().second.empty())
					{
						e.key = order(meshes.front().second.front());
					}
				}
				for (const auto& model : p.posed_models)
				{
					auto& e = entries[p.iw7_index[model.source]];
					e.index = p.iw7_index[model.source];
					auto first = true;
					const auto& meshes = model_infos[asset->dpvs.smodelDrawInsts[model.source].model].meshes;
					for (const auto* material : meshes.empty() ? std::vector<const Material*>{} : meshes.front().second)
					{
						if (material && (first || order(material) < e.key))
						{
							e.key = order(material);
							first = false;
						}
					}
				}
				std::ranges::stable_sort(entries, [](const entry& a, const entry& b)
				{
					const std::string_view na = a.model && a.model->name ? a.model->name : "";
					const std::string_view nb = b.model && b.model->name ? b.model->name : "";
					return std::tie(a.key, na, a.index) < std::tie(b.key, nb, b.index);
				});
				std::vector<unsigned int> moved_to(p.iw7_count);
				for (auto k = 0u; k < entries.size(); k++)
				{
					moved_to[entries[k].index] = k;
				}
				for (auto& index : p.iw7_index)
				{
					if (index != ~0u)
					{
						index = moved_to[index];
					}
				}
			}
			ZONETOOL_INFO("static models: %u of %u placed as they are (%zu models, %u scripted), %zu posed ones with their pose baked in (%u of "
				"%u posed kept their bind pose), %zu as water of the world", next, count, placed_single.size(), scripted, p.posed_models.size(),
				posed_unmatched, posed, p.waters.size());
		}

		const plan& current()
		{
			return current_plan;
		}

		void plan_world_proxies(const zonetool::iw7::GfxWorld* world, const zonetool::iw7::GfxWorldTransientZone* zone,
			const std::vector<std::uint8_t>& casters, const std::string& map_name)
		{
			if (keep_separate())
			{
				return;
			}

			auto& p = current_plan;
			std::map<std::array<int, 4>, std::vector<unsigned int>> cells;
			std::size_t surface_count = 0, triangle_count = 0;
			auto cell_size = 1024.0f;
			for (; cells.empty() || p.proxies.size() + cells.size() > max_proxies; cell_size *= 2.0f)
			{
				cells.clear();
				surface_count = 0;
				triangle_count = 0;
				for (auto s = 0u; s < casters.size(); s++)
				{
					if (!casters[s])
					{
						continue;
					}
					const auto& bounds = world->dpvs.surfacesBounds[s].bounds;
					const auto large = std::max({ bounds.halfSize[0], bounds.halfSize[1], bounds.halfSize[2] }) > cell_size;
					std::array<int, 4> cell{ large ? 1 : 0 };
					for (auto k = 0; k < 3 && !large; k++)
					{
						cell[k + 1] = static_cast<int>(std::floor(bounds.midPoint[k] / cell_size));
					}
					cells[cell].push_back(s);
					surface_count++;
					triangle_count += world->dpvs.surfaces[s].tris.triCount;
				}
				if (cells.size() < 2)
				{
					break;
				}
			}

			for (const auto& [cell, surfaces] : cells)
			{
				shadow_proxy proxy{};
				proxy.name = utils::string::va("t7_smp_%s_%zu", map_name.data(), p.proxies.size());
				for (auto c = 0; c < 3; c++)
				{
					proxy.mins[c] = FLT_MAX;
					proxy.maxs[c] = -FLT_MAX;
				}
				std::map<std::array<float, 3>, std::uint32_t> index_of;
				for (const auto s : surfaces)
				{
					const auto& tris = world->dpvs.surfaces[s].tris;
					for (auto k = 0u; k < tris.triCount * 3u; k++)
					{
						const auto* xyz = zone->vd.vertices[tris.firstVertex + world->draw.indices[tris.baseIndex + k]].xyz;
						const auto [it, added] = index_of.try_emplace({ xyz[0], xyz[1], xyz[2] },
							static_cast<std::uint32_t>(proxy.vertices.size()));
						if (added)
						{
							proxy.vertices.push_back(it->first);
							for (auto c = 0; c < 3; c++)
							{
								proxy.mins[c] = std::min(proxy.mins[c], xyz[c]);
								proxy.maxs[c] = std::max(proxy.maxs[c], xyz[c]);
							}
						}
						proxy.indices.push_back(it->second);
					}
				}
				for (auto c = 0; c < 3; c++)
				{
					proxy.origin[c] = (proxy.mins[c] + proxy.maxs[c]) * 0.5f;
				}
				p.proxies.push_back(std::move(proxy));
			}

			p.iw7_count += static_cast<unsigned int>(cells.size());
			if (p.iw7_count > 0xFFFF)
			{
				ZONETOOL_FATAL("shadow proxies: %u IW7 static models do not fit IW7's 16-bit static model indices", p.iw7_count);
			}
			ZONETOOL_INFO("shadow proxies: %zu opaque world surfaces (%zu triangles) cast through %zu more proxies: IW7's cached sun and "
				"spot shadow maps hold static models only", surface_count, triangle_count, cells.size());
		}

		void umbra_geometry(const unsigned int iw7_index, std::vector<std::array<float, 6>>& member_bounds, std::vector<float>& vertices,
			std::vector<std::uint32_t>& indices)
		{
			member_bounds.clear();
			vertices.clear();
			indices.clear();
			const auto* asset = planned_world;
			if (!asset || iw7_index >= current_plan.proxy_begin)
			{
				return;
			}
			static const GfxWorld* members_of_world = nullptr;
			static std::vector<std::vector<unsigned int>> members_of;
			if (members_of_world != asset)
			{
				members_of_world = asset;
				members_of.assign(current_plan.proxy_begin, {});
				for (auto i = 0u; i < asset->dpvs.smodelCount; i++)
				{
					const auto index = current_plan.iw7_index[i];
					if (index < members_of.size())
					{
						members_of[index].push_back(i);
					}
				}
			}
			std::unordered_map<const Material*, bool> opaque;
			const auto is_opaque = [&](const Material* material)
			{
				auto [it, added] = opaque.try_emplace(material, false);
				if (added && material && world_material::model_blocks_sun(material) && !world_material::bake::alpha_mask_of(material).has_value())
				{
					const auto name = world_material::bake::bo3_template(material);
					it->second = name.find("alpha") == std::string::npos && name.find("atest") == std::string::npos
						&& name.find("foliage") == std::string::npos;
				}
				return it->second;
			};
			for (const auto i : members_of[iw7_index])
			{
				const auto& src = asset->dpvs.smodelDrawInsts[i];
				member_bounds.push_back({ src.mins[0], src.mins[1], src.mins[2], src.maxs[0], src.maxs[1], src.maxs[2] });
				const auto posed = src.numPosedBones || src.posedBones;
				if (posed || src.targetname || src.hidden || src.sanim)
				{
					continue;
				}
				const auto meshes = xmodel::lod_meshes(src.model);
				if (meshes.empty())
				{
					continue;
				}
				const auto& [mesh, mats] = meshes.front();
				for (auto s = 0u; s < mats.size(); s++)
				{
					if (!is_opaque(mats[s]) || s >= static_cast<unsigned int>(mesh->numSurfs))
					{
						continue;
					}
					std::vector<zonetool::iw7::GfxWorldVertex> verts;
					std::vector<unsigned short> faces;
					if (!xmodel_mesh::append_placed_world(mesh, s, 0, mesh->surfs[s].triCount, src.placement.origin, src.placement.axis,
						src.placement.scale, verts, faces, 0xFFFF))
					{
						continue;
					}
					const auto first = static_cast<std::uint32_t>(vertices.size() / 3);
					for (const auto& v : verts)
					{
						vertices.insert(vertices.end(), v.xyz, v.xyz + 3);
					}
					for (const auto f : faces)
					{
						indices.push_back(first + f);
					}
				}
			}
		}

		namespace
		{
			constexpr unsigned int max_light_probes = 64;
			constexpr float probe_surface_offset = 4.0f;

			std::vector<std::vector<std::array<float, 6>>> model_probes;
			const GfxWorld* probes_world = nullptr;

			void unpack_normal(const std::uint32_t packed, float n[3])
			{
				for (auto c = 0; c < 3; c++)
				{
					n[c] = static_cast<float>((packed >> (10 * c)) & 0x3FF) / 1023.0f * 2.0f - 1.0f;
				}
				const auto length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
				for (auto c = 0; c < 3 && length > 0.0f; c++)
				{
					n[c] /= length;
				}
			}

			struct SHProbeSimplexWeights
			{
				unsigned char index[4];
				unsigned char weight[4];
			};
			static_assert(sizeof(SHProbeSimplexWeights) == sizeof(zonetool::iw7::SHProbeSimplexData1));

			float probe_distance_sq(const std::array<float, 6>& probe, const float p[3], const float n[3], const float normal_scale)
			{
				auto d = 0.0f;
				for (auto c = 0; c < 3; c++)
				{
					const auto dp = probe[c] - p[c];
					const auto dn = (probe[3 + c] - n[c]) * normal_scale;
					d += dp * dp + dn * dn;
				}
				return d;
			}

			SHProbeSimplexWeights probe_weights(const std::vector<std::array<float, 6>>& probes, const float normal_scale, const float p[3],
				const float n[3])
			{
				std::array<std::pair<float, unsigned int>, 4> best;
				best.fill({ FLT_MAX, 0u });
				for (auto k = 0u; k < probes.size(); k++)
				{
					const auto d = probe_distance_sq(probes[k], p, n, normal_scale);
					if (d < best[3].first)
					{
						best[3] = { d, k };
						std::ranges::sort(best);
					}
				}
				float w[4]{};
				auto total = 0.0f;
				const auto floor_sq = normal_scale * normal_scale * 0.0025f + 1.0f;
				for (auto k = 0; k < 4; k++)
				{
					w[k] = best[k].first == FLT_MAX ? 0.0f : 1.0f / (best[k].first + floor_sq);
					total += w[k];
				}
				SHProbeSimplexWeights out{};
				auto sum = 0;
				for (auto k = 0; k < 4; k++)
				{
					out.index[k] = static_cast<unsigned char>((best[k].first == FLT_MAX ? best[0].second : best[k].second) + 1);
					out.weight[k] = static_cast<unsigned char>(std::floor(w[k] / total * 255.0f + 0.5f));
					sum += out.weight[k];
				}
				out.weight[0] = static_cast<unsigned char>(std::clamp(out.weight[0] + 255 - sum, 0, 255));
				return out;
			}

			float layout_probes(std::vector<std::array<float, 6>>& samples, const unsigned int max_count, std::vector<std::array<float, 6>>& probes)
			{
				probes.clear();
				if (samples.empty())
				{
					return 0.0f;
				}
				constexpr std::size_t max_samples = 16384;
				if (samples.size() > max_samples)
				{
					std::vector<std::array<float, 6>> kept;
					const auto step = static_cast<double>(samples.size()) / max_samples;
					for (auto k = 0u; k < max_samples; k++)
					{
						kept.push_back(samples[static_cast<std::size_t>(k * step)]);
					}
					samples = std::move(kept);
				}
				float lo[3] = { FLT_MAX, FLT_MAX, FLT_MAX }, hi[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
				for (const auto& s : samples)
				{
					for (auto k = 0; k < 3; k++)
					{
						lo[k] = std::min(lo[k], s[k]);
						hi[k] = std::max(hi[k], s[k]);
					}
				}
				const auto diagonal = std::sqrt((hi[0] - lo[0]) * (hi[0] - lo[0]) + (hi[1] - lo[1]) * (hi[1] - lo[1]) + (hi[2] - lo[2]) * (hi[2] - lo[2]));
				const auto normal_scale = std::max(32.0f, diagonal / 8.0f);
				const auto count = static_cast<unsigned int>(std::min<std::size_t>(max_count, samples.size()));

				std::vector<std::array<float, 6>> centres{ samples.front() };
				std::vector<float> nearest(samples.size(), FLT_MAX);
				while (centres.size() < count)
				{
					auto farthest = 0u;
					for (auto s = 0u; s < samples.size(); s++)
					{
						nearest[s] = std::min(nearest[s], probe_distance_sq(centres.back(), samples[s].data(), &samples[s][3], normal_scale));
						if (nearest[s] > nearest[farthest])
						{
							farthest = s;
						}
					}
					if (nearest[farthest] <= 0.0f)
					{
						break;
					}
					centres.push_back(samples[farthest]);
				}
				std::vector<unsigned int> owner(samples.size(), 0u);
				for (auto iteration = 0; iteration < 10; iteration++)
				{
					for (auto s = 0u; s < samples.size(); s++)
					{
						auto best = FLT_MAX;
						for (auto k = 0u; k < centres.size(); k++)
						{
							const auto d = probe_distance_sq(centres[k], samples[s].data(), &samples[s][3], normal_scale);
							if (d < best)
							{
								best = d;
								owner[s] = k;
							}
						}
					}
					std::vector<std::array<double, 6>> sums(centres.size(), std::array<double, 6>{});
					std::vector<unsigned int> counts(centres.size(), 0u);
					for (auto s = 0u; s < samples.size(); s++)
					{
						for (auto k = 0; k < 6; k++)
						{
							sums[owner[s]][k] += samples[s][k];
						}
						counts[owner[s]]++;
					}
					for (auto k = 0u; k < centres.size(); k++)
					{
						if (counts[k])
						{
							for (auto j = 0; j < 6; j++)
							{
								centres[k][j] = static_cast<float>(sums[k][j] / counts[k]);
							}
						}
					}
				}
				for (auto k = 0u; k < centres.size(); k++)
				{
					auto best = FLT_MAX;
					const std::array<float, 6>* at = nullptr;
					for (auto s = 0u; s < samples.size(); s++)
					{
						if (owner[s] != k)
						{
							continue;
						}
						const auto d = probe_distance_sq(centres[k], samples[s].data(), &samples[s][3], normal_scale);
						if (d < best)
						{
							best = d;
							at = &samples[s];
						}
					}
					if (!at)
					{
						continue;
					}
					auto probe = *at;
					for (auto j = 0; j < 3; j++)
					{
						probe[j] += probe[3 + j] * probe_surface_offset;
					}
					probes.push_back(probe);
				}
				return normal_scale;
			}

			struct model_probe_layout
			{
				std::vector<std::array<float, 6>> probes;
				float normal_scale = 0.0f;
			};
			std::unordered_map<const XModel*, model_probe_layout> single_layouts;
			std::unordered_map<const XModelMesh*, const model_probe_layout*> mesh_layouts;

			void plan_light_probes()
			{
				const auto* asset = planned_world;
				probes_world = asset;
				model_probes.assign(current_plan.proxy_begin, {});
				single_layouts.clear();
				mesh_layouts.clear();
				std::vector<const XModel*> models;
				for (auto i = 0u; i < asset->dpvs.smodelCount; i++)
				{
					const auto& src = asset->dpvs.smodelDrawInsts[i];
					if (current_plan.iw7_index[i] >= current_plan.proxy_begin || src.numPosedBones || src.posedBones || !src.model
						|| keep_separate() || single_layouts.contains(src.model))
					{
						continue;
					}
					const auto meshes = xmodel::lod_meshes(src.model);
					if (meshes.empty() || std::ranges::any_of(meshes, [](const auto& m) { return !m.first; }))
					{
						continue;
					}
					single_layouts.emplace(src.model, model_probe_layout{});
					models.push_back(src.model);
				}
				parallel_for(static_cast<std::uint32_t>(models.size()), [&](const std::uint32_t k, std::uint32_t)
				{
					const auto meshes = xmodel::lod_meshes(models[k]);
					std::vector<std::array<float, 6>> samples;
					xmodel_mesh::model_space_vertices(meshes.front().first, samples);
					float lo[3] = { FLT_MAX, FLT_MAX, FLT_MAX }, hi[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
					for (const auto& s : samples)
					{
						for (auto c = 0; c < 3; c++)
						{
							lo[c] = std::min(lo[c], s[c]);
							hi[c] = std::max(hi[c], s[c]);
						}
					}
					const auto diagonal = samples.empty() ? 0.0f
						: std::sqrt((hi[0] - lo[0]) * (hi[0] - lo[0]) + (hi[1] - lo[1]) * (hi[1] - lo[1]) + (hi[2] - lo[2]) * (hi[2] - lo[2]));
					const auto count = std::clamp(static_cast<unsigned int>(std::ceil(diagonal / 96.0f)), 4u, max_light_probes);
					auto& layout = single_layouts.at(models[k]);
					layout.normal_scale = layout_probes(samples, count, layout.probes);
				});
				for (const auto* model : models)
				{
					const auto& layout = single_layouts.at(model);
					if (layout.probes.empty())
					{
						continue;
					}
					for (const auto& [mesh, mats] : xmodel::lod_meshes(model))
					{
						const auto [entry, inserted] = mesh_layouts.emplace(mesh, &layout);
						if (!inserted && entry->second && entry->second->probes != layout.probes)
						{
							entry->second = nullptr;
						}
					}
				}
				std::unordered_set<unsigned int> baked_pose;
				for (const auto& model : current_plan.posed_models)
				{
					baked_pose.insert(model.source);
				}
				auto singles = 0u, single_probe_count = 0u;
				for (auto i = 0u; i < asset->dpvs.smodelCount; i++)
				{
					const auto& src = asset->dpvs.smodelDrawInsts[i];
					const auto index = current_plan.iw7_index[i];
					const auto found = !baked_pose.contains(i) && index < model_probes.size() ? single_layouts.find(src.model) : single_layouts.end();
					if (found == single_layouts.end() || found->second.probes.empty())
					{
						continue;
					}
					auto& out = model_probes[index];
					out.clear();
					for (const auto& local : found->second.probes)
					{
						std::array<float, 6> world{};
						for (auto c = 0; c < 3; c++)
						{
							world[c] = src.placement.origin[c] + src.placement.scale * (local[0] * src.placement.axis[0][c]
								+ local[1] * src.placement.axis[1][c] + local[2] * src.placement.axis[2][c]);
							world[3 + c] = local[3] * src.placement.axis[0][c] + local[4] * src.placement.axis[1][c] + local[5] * src.placement.axis[2][c];
						}
						const auto length = std::sqrt(world[3] * world[3] + world[4] * world[4] + world[5] * world[5]);
						for (auto c = 3; c < 6 && length > 0.0f; c++)
						{
							world[c] /= length;
						}
						out.push_back(world);
					}
					singles++;
					single_probe_count += static_cast<unsigned int>(out.size());
				}
				ZONETOOL_INFO("static models: %u lit by %u light probes (%zu models, up to %u each); a vertex blends four", singles,
					single_probe_count, models.size(), max_light_probes);
			}
		}

		bool has_probe_simplex(const XModelMesh* mesh)
		{
			if (!planned_world)
			{
				return false;
			}
			if (probes_world != planned_world)
			{
				plan_light_probes();
			}
			const auto found = mesh_layouts.find(mesh);
			return found != mesh_layouts.end() && found->second;
		}

		std::string probe_weight_material(const std::string& material)
		{
			const auto [entry, inserted] = probe_weight_names.try_emplace(material, material);
			if (inserted && material.starts_with("mo/"))
			{
				const auto copy = "mopw/" + material.substr(3);
				if (copy_material(material, copy, use_probe_weights))
				{
					entry->second = copy;
				}
			}
			return entry->second;
		}

		bool write_probe_simplex(const XModelMesh* mesh, const float p[3], const float n[3], unsigned char out[8])
		{
			if (!has_probe_simplex(mesh))
			{
				return false;
			}
			const auto found = mesh_layouts.find(mesh);
			const auto weights = probe_weights(found->second->probes, found->second->normal_scale, p, n);
			std::memcpy(out, &weights, sizeof(weights));
			return true;
		}

		const std::vector<std::array<float, 6>>& light_probes(const unsigned int iw7_index)
		{
			static const std::vector<std::array<float, 6>> none;
			if (!planned_world)
			{
				return none;
			}
			if (probes_world != planned_world)
			{
				plan_light_probes();
			}
			return iw7_index < model_probes.size() ? model_probes[iw7_index] : none;
		}

		std::vector<unsigned short> remap_indices(const unsigned short* indices, const unsigned int count)
		{
			std::vector<unsigned short> out;
			out.reserve(count);
			std::unordered_set<unsigned int> seen;
			for (auto i = 0u; i < count; i++)
			{
				const auto mapped = current_plan.iw7_index.at(indices[i]);
				if (mapped != ~0u && seen.insert(mapped).second)
				{
					out.push_back(static_cast<unsigned short>(mapped));
				}
			}
			return out;
		}

		namespace
		{
			struct single_bone_surface
			{
				std::string material;
				std::vector<zonetool::iw7::GfxPackedVertex> verts;
				std::vector<zonetool::iw7::Face> faces;
				float himip = 0.0f;
			};

			void dump_single_bone_model(const std::string& name, const scr_string_t bone, const float dist, const std::vector<single_bone_surface>& surfaces)
			{
				utils::memory::allocator allocator;
				auto* model = allocator.allocate<zonetool::iw7::XModel>();
				model->name = allocator.duplicate_string(name);
				model->numLods = 1;
				model->numBones = 1;
				model->numRootBones = 1;
				model->scale = 1.0f;
				model->boneNames = allocator.allocate_array<zonetool::iw7::scr_string_t>(1);
				model->boneNames[0] = static_cast<zonetool::iw7::scr_string_t>(bone);
				model->partClassification = allocator.allocate_array<unsigned char>(1);
				model->baseMat = allocator.allocate_array<zonetool::iw7::DObjAnimMat>(1);
				model->baseMat[0].quat[3] = 1.0f;
				model->baseMat[0].transWeight = 2.0f;

				float mins[3] = { FLT_MAX, FLT_MAX, FLT_MAX }, maxs[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
				auto* surfs = allocator.allocate<zonetool::iw7::XModelSurfs>();
				surfs->name = allocator.duplicate_string(name + "_lod0");
				surfs->numsurfs = static_cast<unsigned short>(surfaces.size());
				surfs->surfs = allocator.allocate_array<zonetool::iw7::XSurface>(surfaces.size());
				surfs->partBits[0] = static_cast<int>(0x80000000u);
				model->materialHandles = allocator.allocate_array<zonetool::iw7::Material*>(surfaces.size());
				model->invHighMipRadius = allocator.allocate_array<unsigned short>(surfaces.size());
				for (auto s = 0u; s < surfaces.size(); s++)
				{
					const auto& [material, verts, faces, himip] = surfaces[s];
					auto& surf = surfs->surfs[s];
					surf.flags = zonetool::iw7::SURF_FLAG_SELF_VISIBILITY;
					surf.vertCount = static_cast<unsigned short>(verts.size());
					surf.triCount = static_cast<unsigned short>(faces.size());
					surf.verts0.packedVerts0 = allocator.allocate_array<zonetool::iw7::GfxPackedVertex>(verts.size());
					std::memcpy(surf.verts0.packedVerts0, verts.data(), verts.size() * sizeof(zonetool::iw7::GfxPackedVertex));
					surf.triIndices = allocator.allocate_array<zonetool::iw7::Face>(faces.size());
					std::memcpy(surf.triIndices, faces.data(), faces.size() * sizeof(zonetool::iw7::Face));
					surf.rigidVertListCount = 1;
					surf.rigidVertLists = allocator.allocate_array<zonetool::iw7::XRigidVertList>(1);
					surf.rigidVertLists[0].boneOffsetIndex = 0;
					surf.rigidVertLists[0].vertCount = surf.vertCount;
					surf.rigidVertLists[0].triOffset = 0;
					surf.rigidVertLists[0].triCount = surf.triCount;
					surf.partBits[0] = static_cast<int>(0x80000000u);
					for (const auto& v : verts)
					{
						for (auto c = 0; c < 3; c++)
						{
							mins[c] = std::min(mins[c], v.xyz[c]);
							maxs[c] = std::max(maxs[c], v.xyz[c]);
						}
					}
					model->materialHandles[s] = allocator.allocate<zonetool::iw7::Material>();
					model->materialHandles[s]->name = allocator.duplicate_string(material);
					model->invHighMipRadius[s] = xmodel::inv_high_mip_radius(himip);
				}
				zonetool::iw7::xsurface::dump(surfs);

				auto& lod = model->lodInfo[0];
				lod.dist = dist;
				lod.numsurfs = surfs->numsurfs;
				lod.surfIndex = 0;
				lod.modelSurfs = allocator.allocate<zonetool::iw7::XModelSurfs>();
				lod.modelSurfs->name = surfs->name;
				lod.partBits[0] = static_cast<int>(0x80000000u);
				for (auto k = 1; k < 6; k++)
				{
					model->lodInfo[k].dist = 1000000.0f;
				}
				model->numsurfs = static_cast<unsigned short>(surfaces.size());

				auto radius_sq = 0.0f;
				for (auto c = 0; c < 3; c++)
				{
					const auto r = std::max(std::fabs(mins[c]), std::fabs(maxs[c]));
					radius_sq += r * r;
				}
				model->boneInfo = allocator.allocate_array<zonetool::iw7::XBoneInfo>(1);
				compute(&model->boneInfo[0].bounds, mins, maxs);
				model->boneInfo[0].radiusSquared = radius_sq;
				model->radius = std::sqrt(radius_sq);
				compute(&model->bounds, mins, maxs);

				model->collLod = 0xFF;
				model->flags = 0x40;
				model->hasLods = 1;
				model->shadowCutoffLod = 6;
				model->characterCollBoundsType = 1;
				model->unknownIndex = 0xFF;
				model->unknownIndex2 = 0xFF;
				zonetool::iw7::xmodel::dump(model);
			}

			void dump_posed_model(const posed_model& posed)
			{
				const auto& src = planned_world->dpvs.smodelDrawInsts[posed.source];
				const auto& info = model_infos[src.model];
				const auto& [mesh, mats] = info.meshes.front();
				const auto radii = xmodel::himip_inv_sq_radii(src.model);

				std::vector<const Material*> materials;
				std::vector<single_bone_surface> merged;
				for (auto s = 0u; s < mats.size(); s++)
				{
					const auto name = material::get_converted_name(const_cast<Material*>(mats[s]));
					const auto at = static_cast<std::size_t>(std::ranges::find(merged, name, &single_bone_surface::material) - merged.begin());
					if (at == merged.size())
					{
						materials.push_back(mats[s]);
						merged.push_back({ name });
					}
					xmodel_mesh::surface_transform transform{};
					if (mats[s])
					{
						const auto& mat_info = world_material::get_model(mats[s]);
						transform = { { mat_info.uv_origin[0], mat_info.uv_origin[1] }, { mat_info.uv_span[0], mat_info.uv_span[1] },
							mat_info.vertex_alpha, mat_info.vertex_alpha_map };
					}
					if (!xmodel_mesh::append_posed(mesh, s, transform, posed.skin, src.placement.origin, src.placement.axis, src.placement.scale,
						src.center, merged[at].verts, merged[at].faces))
					{
						ZONETOOL_FATAL("posed static model %s: surface %u of %s did not fit", posed.name.data(), s, mesh->name);
					}
					if (!radii.empty() && s < radii.front().size())
					{
						merged[at].himip = std::max(merged[at].himip, radii.front()[s]);
					}
				}

				std::vector<std::size_t> order(merged.size());
				std::iota(order.begin(), order.end(), 0u);
				std::ranges::stable_sort(order, {}, [&](const std::size_t at)
				{
					return world_material::model_draw_order(materials[at]);
				});
				std::vector<single_bone_surface> surfaces;
				for (const auto at : order)
				{
					surfaces.push_back(std::move(merged[at]));
				}
				const auto dist = xmodel::lod_dist(src.model, info.lods - 1) * src.placement.scale;
				dump_single_bone_model(posed.name, src.model->boneNames[0], dist, surfaces);
			}

			void dump_shadow_proxy(const shadow_proxy& proxy)
			{
				std::vector<single_bone_surface> surfaces;
				std::unordered_map<std::uint32_t, std::uint16_t> world_vertex;
				for (std::size_t t = 0; t < proxy.indices.size(); t += 3)
				{
					if (surfaces.empty() || surfaces.back().verts.size() + 3 > max_vertices || surfaces.back().faces.size() + 2 > max_vertices)
					{
						surfaces.push_back({ proxy_material });
						world_vertex.clear();
					}
					auto& surface = surfaces.back();
					std::uint16_t corner[3];
					for (auto k = 0; k < 3; k++)
					{
						const auto source = proxy.indices[t + k];
						const auto [it, added] = world_vertex.try_emplace(source, static_cast<std::uint16_t>(surface.verts.size()));
						if (added)
						{
							zonetool::iw7::GfxPackedVertex vertex{};
							for (auto c = 0; c < 3; c++)
							{
								vertex.xyz[c] = proxy.vertices[source][c] - proxy.origin[c];
							}
							surface.verts.push_back(vertex);
						}
						corner[k] = it->second;
					}
					surface.faces.push_back({ corner[0], corner[1], corner[2] });
					surface.faces.push_back({ corner[0], corner[2], corner[1] }); // w_ shadow passes cull no side
				}
				if (surfaces.size() > max_surfaces)
				{
					ZONETOOL_FATAL("shadow proxy %s: %zu surfaces, IW7 draws 16 a static model LOD", proxy.name.data(), surfaces.size());
				}
				dump_single_bone_model(proxy.name, SL_GetString("tag_origin"), 1000000.0f, surfaces);
			}
		}

		void dump_all()
		{
			if (!planned_world)
			{
				return;
			}
			for (const auto& posed : current_plan.posed_models)
			{
				dump_posed_model(posed);
			}
			if (current_plan.proxies.empty())
			{
				return;
			}
			const auto* donor = world_techset_donors::find(proxy_techset);
			if (!donor)
			{
				ZONETOOL_FATAL("shadow proxies: no donor for techset %s", proxy_techset);
			}
			std::vector<std::pair<std::uint32_t, std::string>> images;
			for (auto t = 0u; t < donor->texture_count; t++)
			{
				images.emplace_back(donor->textures[t].type_hash, donor->textures[t].stock_image);
				gfximage::dump_used(donor->textures[t].stock_image);
			}
			world_material::bake::write_stock_material(proxy_material, proxy_techset, images);
			for (const auto& proxy : current_plan.proxies)
			{
				dump_shadow_proxy(proxy);
			}
			ZONETOOL_INFO("static models: %zu posed models and %zu shadow proxies written", current_plan.posed_models.size(),
				current_plan.proxies.size());
		}

		bool collides_with_world(const XModel* model)
		{
			return planned_world && !keep_separate() && !own_collision.contains(model);
		}

		bool drawn(const XModel* model)
		{
			return !planned_world || placed_single.contains(model);
		}

		std::vector<std::string> model_names()
		{
			std::vector<std::string> out;
			for (const auto& posed : current_plan.posed_models)
			{
				out.push_back(posed.name);
			}
			for (const auto& proxy : current_plan.proxies)
			{
				out.push_back(proxy.name);
			}
			return out;
		}

		void clear()
		{
			current_plan = {};
			planned_world = nullptr;
			placed_single.clear();
			own_collision.clear();
			model_infos.clear();
			probe_weight_names.clear();
		}
	}
}
