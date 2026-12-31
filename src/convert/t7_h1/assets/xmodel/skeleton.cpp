#include <std_include.hpp>
#include "skeleton.hpp"

#include <iw7_h1/assets/rig/xanim_tracks.hpp>
#include <t7_iw7/assets/xanim.hpp>
#include <t7_iw7/assets/xmodel.hpp>
#include <t7_iw7/assets/xmodel_collision.hpp>
#include <formats/cast/bone_rig.hpp>

#include <numbers>

namespace zonetool::t7::converter::h1::xmodel::skeleton
{
	namespace
	{
		namespace stage = zonetool::t7::converter::iw7;
		namespace tracks = zonetool::iw7::converter::h1::xanim_tracks;

		constexpr auto max_bones = 254;

		int get_bone_count(const XModel* asset)
		{
			return asset->numBones + asset->numCosmeticBones;
		}

		template <typename F>
		void for_each_vertex(const XModel* asset, F&& callback)
		{
			for (const auto& mesh : stage::xmodel::lod_meshes(asset) | std::views::keys)
			{
				stage::xmodel_mesh::for_each_vertex(mesh, callback);
			}
		}

		std::vector<double> get_weights(const XModel* asset)
		{
			std::vector<double> weights(get_bone_count(asset));
			for_each_vertex(asset, [&](const float*, const stage::xmodel_mesh::vertex_bones& vertex)
			{
				for (auto i = 0u; i < vertex.count; i++)
				{
					if (vertex.bone[i] < weights.size())
					{
						weights[vertex.bone[i]] += vertex.weight[i];
					}
				}
			});

			return weights;
		}

		bool is_kept(const bone_map& bones, const int bone)
		{
			return bones.empty() || bones.to_bo3[bones(static_cast<std::uint16_t>(bone))] == bone;
		}

		void add_mesh_extents(const XModel* asset, const bone_map& bones, const target::XModel* new_asset, std::vector<bone_extent>& extents)
		{
			std::vector<stage::xmodel_collision::bone_frame> frames;
			for (auto i = 0; i < new_asset->numBones; i++)
			{
				zonetool::iw7::DObjAnimMat mat{};
				static_assert(sizeof(mat) == sizeof(new_asset->baseMat[i]));
				std::memcpy(&mat, &new_asset->baseMat[i], sizeof(mat));
				frames.emplace_back(stage::xmodel_collision::frame_of(mat));
			}

			for_each_vertex(asset, [&](const float* xyz, const stage::xmodel_mesh::vertex_bones& vertex)
			{
				const auto source = vertex.bone[0];
				if (source >= get_bone_count(asset) || (source < asset->numBones && is_kept(bones, source)))
				{
					return;
				}

				const auto bone = bones(source);
				const auto local = stage::xmodel_collision::to_bone(frames[bone], {xyz[0], xyz[1], xyz[2]});
				auto& extent = extents[bone];
				auto distance = 0.0f;
				for (auto axis = 0; axis < 3; axis++)
				{
					extent.mins[axis] = std::min(extent.mins[axis], local[axis]);
					extent.maxs[axis] = std::max(extent.maxs[axis], local[axis]);
					distance += local[axis] * local[axis];
				}

				extent.radius_squared = std::max(extent.radius_squared, distance);
			});
		}

		template <typename T>
		void append(T*& values, const std::size_t count, const T* added, const std::size_t added_count, utils::memory::allocator& allocator)
		{
			auto* result = allocator.allocate_array<T>(count + added_count);
			std::copy_n(values, count, result);
			std::copy_n(added, added_count, result + count);
			values = result;
		}

		bone_rig::transform get_transform(const target::DObjAnimMat& mat)
		{
			return {{mat.quat[0], mat.quat[1], mat.quat[2], mat.quat[3]}, {mat.trans[0], mat.trans[1], mat.trans[2]}};
		}

		cast::quat_t get_rotation(const std::array<float, 3>& angles) // AnglesToAxis
		{
			const auto about = [](const float degrees, const int axis)
			{
				const auto half = degrees * std::numbers::pi_v<float> / 360.0f;
				cast::quat_t rotation{{0.0f, 0.0f, 0.0f, std::cos(half)}};
				rotation.v[axis] = std::sin(half);
				return rotation;
			};

			return bone_rig::multiply(about(angles[1], 2), bone_rig::multiply(about(angles[0], 1), about(angles[2], 0)));
		}

		void convert_bone_info(const XModel* asset, const bone_map& bones, target::XModel* new_asset, utils::memory::allocator& allocator)
		{
			std::vector<bone_extent> extents(new_asset->numBones);
			for (auto i = 0; i < asset->numBones; i++)
			{
				if (!is_kept(bones, i))
				{
					continue;
				}

				const auto& info = asset->boneInfo[i];
				auto& extent = extents[bones(static_cast<std::uint16_t>(i))];
				std::copy_n(info.bounds[0], 3, extent.mins.begin());
				std::copy_n(info.bounds[1], 3, extent.maxs.begin());
				extent.radius_squared = info.radiusSquared;
			}

			if (asset->numCosmeticBones || !bones.empty())
			{
				add_mesh_extents(asset, bones, new_asset, extents);
			}

			new_asset->boneInfo = allocator.allocate_array<target::XBoneInfo>(new_asset->numBones);
			for (auto i = 0; i < new_asset->numBones; i++)
			{
				const auto& extent = extents[i];
				auto& info = new_asset->boneInfo[i];
				for (auto axis = 0; axis < 3 && extent.mins[axis] <= extent.maxs[axis]; axis++)
				{
					info.bounds.midPoint[axis] = (extent.mins[axis] + extent.maxs[axis]) * 0.5f;
					info.bounds.halfSize[axis] = (extent.maxs[axis] - extent.mins[axis]) * 0.5f;
				}

				info.radiusSquared = extent.radius_squared;
			}
		}

		bone_map make_map(const std::vector<int>& merged)
		{
			bone_map bones;
			bones.to_iw7.resize(merged.size());
			for (auto i = 0u; i < merged.size(); i++)
			{
				if (merged[i] < 0)
				{
					bones.to_iw7[i] = static_cast<std::uint16_t>(bones.to_bo3.size());
					bones.to_bo3.emplace_back(static_cast<std::uint16_t>(i));
				}
			}

			for (auto i = 0u; i < merged.size(); i++)
			{
				auto bone = static_cast<int>(i);
				while (merged[bone] >= 0)
				{
					bone = merged[bone];
				}

				bones.to_iw7[i] = bones.to_iw7[bone];
			}

			return bones;
		}

		bone_rig::transform get_world(const XModel* asset, const int bone)
		{
			const auto& mat = asset->baseMat[bone];
			return {{mat.quat[0], mat.quat[1], mat.quat[2], mat.quat[3]}, {mat.trans[0], mat.trans[1], mat.trans[2]}};
		}

		bone_rig::transform get_bind(const XModel* asset, const int parent, const int bone)
		{
			const auto world = get_world(asset, bone);
			return parent < 0 ? world : bone_rig::compose(bone_rig::invert(get_world(asset, parent)), world);
		}

		std::vector<float> get_radii(const XModel* asset) // of the mesh around each bone, negative without one
		{
			std::vector<float> radii(get_bone_count(asset), -1.0f);
			for_each_vertex(asset, [&](const float* xyz, const stage::xmodel_mesh::vertex_bones& vertex)
			{
				for (const auto bone : std::span(vertex.bone).first(vertex.count))
				{
					const auto& center = asset->baseMat[bone].trans;
					radii.at(bone) = std::max(radii.at(bone), std::hypot(xyz[0] - center[0], xyz[1] - center[1], xyz[2] - center[2]));
				}
			});

			return radii;
		}

		std::vector<std::vector<bone_rig::transform>> get_poses(const XModel* asset, const std::vector<int>& parents, const std::vector<XAnimParts*>& anims) // of each bone
		{
			constexpr auto poses_per_anim = 60u;
			const auto count = get_bone_count(asset);
			std::vector<std::vector<bone_rig::transform>> poses(count);
			utils::memory::allocator allocator;
			for (auto* anim : anims)
			{
				const auto* parts = stage::xanim::convert(anim, allocator);
				std::unordered_map<std::string, tracks::bone_track> moves;
				for (auto& track : tracks::decode(parts))
				{
					moves.try_emplace(track.name, std::move(track));
				}

				std::unordered_map<std::string, bone_rig::bone_keys> keys;
				for (auto i = 0; i < count; i++)
				{
					const std::string name = SL_ConvertToString(asset->boneNames[i]);
					const auto move = moves.find(name);
					if (move == moves.end())
					{
						continue;
					}

					auto& bone = keys[name];
					bone.rotation = move->second.rotation;
					bone.translation = move->second.translation;
					if (bone.rotation.empty())
					{
						bone.rotation.emplace_back(0, cast::quat_t{});
					}

					for (auto& position : bone.translation | std::views::values)
					{
						position = bone_rig::add(position, get_bind(asset, parents[i], i).position); // the keys count from the rest position
					}
				}

				const auto pose_count = std::min<unsigned int>(parts->numframes + 1u, poses_per_anim);
				for (auto pose = 0u; pose < pose_count; pose++)
				{
					const auto frame = pose * parts->numframes / std::max(pose_count - 1, 1u);
					for (auto i = 0; i < count; i++)
					{
						const auto local = bone_rig::sample_local(keys, SL_ConvertToString(asset->boneNames[i]), get_bind(asset, parents[i], i), frame);
						poses[i].emplace_back(parents[i] < 0 ? local : bone_rig::compose(poses[parents[i]].back(), local));
					}
				}
			}

			return poses;
		}

		float get_error(const XModel* asset, const std::vector<std::vector<bone_rig::transform>>& poses, const float radius, const int bone, const int leader,
			const float limit) // units, when the mesh of a bone follows another one
		{
			auto error = 0.0f;
			const auto rest = get_world(asset, bone);
			const auto from_leader = bone_rig::compose(bone_rig::invert(get_world(asset, leader)), rest);
			for (auto corner = 0; corner < 7 && error <= limit; corner++)
			{
				cast::vec3_t offset{};
				if (corner)
				{
					offset.v[(corner - 1) / 2] = corner % 2 ? radius : -radius;
				}

				const auto led_offset = bone_rig::to_world(from_leader, offset);
				for (auto pose = 0u; pose < poses[bone].size() && error <= limit; pose++)
				{
					const auto own = bone_rig::to_world(poses[bone][pose], offset);
					const auto led = bone_rig::to_world(poses[leader][pose], led_offset);
					error = std::max(error, bone_rig::length(bone_rig::sub(own, led)));
				}
			}

			return error;
		}
	}

	std::vector<int> get_parents(const XModel* asset)
	{
		std::vector<int> parents(get_bone_count(asset), -1);
		for (auto i = static_cast<int>(asset->numRootBones); i < get_bone_count(asset); i++)
		{
			const auto value = static_cast<int>(asset->parentList[i - asset->numRootBones]);
			parents[i] = i < asset->numBones ? i - value : value;
		}

		return parents;
	}

	bone_map map_bones(const XModel* asset)
	{
		const auto count = get_bone_count(asset);
		if (count <= max_bones)
		{
			return {};
		}

		const auto parents = get_parents(asset);
		auto weights = get_weights(asset);
		std::vector<int> child_counts(count);
		for (const auto parent : parents)
		{
			if (parent >= 0)
			{
				child_counts[parent]++;
			}
		}

		std::vector<int> merged(count, -1);
		for (auto left = count; left > max_bones; left--)
		{
			auto lightest = -1;
			for (auto i = static_cast<int>(asset->numBones); i < count; i++)
			{
				const auto is_leaf = merged[i] < 0 && !child_counts[i] && parents[i] >= 0;
				if (is_leaf && (lightest < 0 || weights[i] < weights[lightest]))
				{
					lightest = i;
				}
			}

			if (lightest < 0)
			{
				throw std::runtime_error(std::format("{} bones, H1 allows {}", count, max_bones));
			}

			const auto parent = parents[lightest];
			merged[lightest] = parent;
			weights[parent] += weights[lightest];
			child_counts[parent]--;
		}

		const auto bones = make_map(merged);
		ZONETOOL_WARNING("XModel \"%s\": %d cosmetic bones are merged into their parents, H1 allows %d bones", asset->name, count - max_bones, max_bones);
		return bones;
	}

	bone_map merge_bones(const XModel* asset, const std::vector<XAnimParts*>& anims, const float max_error)
	{
		const auto count = get_bone_count(asset);
		const auto parents = get_parents(asset);
		const auto radii = get_radii(asset);
		const auto poses = get_poses(asset, parents, anims);
		if (std::ranges::any_of(std::views::iota(0, count), [&](const int bone) { return parents[bone] >= bone; }))
		{
			return map_bones(asset);
		}

		std::vector<int> merged(count, -1);
		std::vector<int> child_counts(count);
		std::vector<std::vector<int>> meshes(count); // the bones whose mesh a bone moves
		for (auto i = 0; i < count; i++)
		{
			if (parents[i] >= 0)
			{
				child_counts[parents[i]]++;
			}

			if (radii[i] >= 0.0f)
			{
				meshes[i].emplace_back(i);
			}
		}

		const auto find_leader = [&](const int bone)
		{
			auto leader = -1;
			auto least = max_error;
			for (auto i = 0; i < count; i++)
			{
				if (i == bone || merged[i] >= 0)
				{
					continue;
				}

				auto error = 0.0f;
				for (auto mesh = meshes[bone].begin(); mesh != meshes[bone].end() && error <= least; ++mesh)
				{
					error = std::max(error, get_error(asset, poses, radii[*mesh], *mesh, i, least));
				}

				if (error <= least)
				{
					least = error;
					leader = i;
				}
			}

			return leader;
		};

		for (auto is_done = false; !std::exchange(is_done, true);)
		{
			for (auto i = count - 1; i >= 0; i--)
			{
				const std::string_view name = SL_ConvertToString(asset->boneNames[i]);
				const auto is_tag = name.starts_with("tag_") && !name.ends_with("_end"); // the ends of a rig are no tags
				if (parents[i] < 0 || merged[i] >= 0 || child_counts[i] || is_tag)
				{
					continue;
				}

				const auto leader = meshes[i].empty() ? parents[i] : find_leader(i);
				if (leader < 0)
				{
					continue;
				}

				merged[i] = leader;
				child_counts[parents[i]]--;
				meshes[leader].insert(meshes[leader].end(), meshes[i].begin(), meshes[i].end());
				is_done = false;
			}
		}

		const auto bones = make_map(merged);
		return bones.to_bo3.size() > max_bones ? map_bones(asset) : bones;
	}

	void make_root(const XModel* asset, target::XModel* new_asset, utils::memory::allocator& allocator)
	{
		new_asset->numBones = 1;
		new_asset->numRootBones = 1;
		new_asset->boneNames = allocator.allocate<target::scr_string_t>();
		*new_asset->boneNames = static_cast<target::scr_string_t>(asset->boneNames[0]);
		new_asset->partClassification = allocator.allocate<unsigned char>();
		new_asset->baseMat = allocator.allocate<target::DObjAnimMat>();
		new_asset->baseMat->quat[3] = 1.0f;
		new_asset->baseMat->transWeight = 2.0f;
		new_asset->boneInfo = allocator.allocate<target::XBoneInfo>();
	}

	void convert(const XModel* asset, const bone_map& bones, target::XModel* new_asset, utils::memory::allocator& allocator)
	{
		const auto count = bones.empty() ? get_bone_count(asset) : static_cast<int>(bones.to_bo3.size());
		const auto child_count = count - asset->numRootBones;
		const auto parents = get_parents(asset);
		new_asset->numBones = static_cast<unsigned char>(count);
		new_asset->numRootBones = asset->numRootBones;
		new_asset->boneNames = allocator.allocate_array<target::scr_string_t>(count);
		new_asset->partClassification = allocator.allocate_array<unsigned char>(count);
		new_asset->baseMat = allocator.allocate_array<target::DObjAnimMat>(count);
		new_asset->parentList = allocator.allocate_array<unsigned char>(child_count);
		new_asset->tagAngles = allocator.allocate_array<target::XModelAngle>(child_count);
		new_asset->tagPositions = allocator.allocate_array<target::XModelTagPos>(child_count);

		const auto* positions = reinterpret_cast<const vec3_t*>(asset->tagPositions);
		const auto pack_angle = [](const short value)
		{
			return zonetool::QuatInt16::ToInt16(half_float::half_to_float(value));
		};

		for (auto i = 0; i < count; i++)
		{
			const auto source = bones.empty() ? i : static_cast<int>(bones.to_bo3[i]);
			new_asset->boneNames[i] = static_cast<target::scr_string_t>(asset->boneNames[source]);
			new_asset->partClassification[i] = asset->partClassification && source < asset->numBones ? asset->partClassification[source] : 0;
			static_assert(sizeof(target::DObjAnimMat) == sizeof(DObjAnimMat));
			std::memcpy(&new_asset->baseMat[i], &asset->baseMat[source], sizeof(target::DObjAnimMat));
			if (i < asset->numRootBones)
			{
				continue;
			}

			const auto child = i - asset->numRootBones;
			const auto source_child = source - asset->numRootBones;
			const auto distance = i - static_cast<int>(bones(static_cast<std::uint16_t>(parents[source])));
			if (distance < 1 || distance > std::numeric_limits<unsigned char>::max())
			{
				throw std::runtime_error(std::format("the parent of bone {} is {} bones back", i, distance));
			}

			new_asset->parentList[child] = static_cast<unsigned char>(distance);
			const auto& angles = asset->tagAngles[source_child];
			new_asset->tagAngles[child] = {pack_angle(angles.x), pack_angle(angles.y), pack_angle(angles.z), pack_angle(angles.w)};
			if (positions)
			{
				new_asset->tagPositions[child] = {positions[source_child][0], positions[source_child][1], positions[source_child][2]};
			}
		}

		convert_bone_info(asset, bones, new_asset, allocator);
	}

	void make_root(target::XModel* new_asset, const std::string& bone, utils::memory::allocator& allocator)
	{
		new_asset->numBones = 1;
		new_asset->numRootBones = 1;
		new_asset->boneNames = allocator.allocate<target::scr_string_t>();
		new_asset->boneNames[0] = static_cast<target::scr_string_t>(SL_GetString(bone.data()));
		new_asset->partClassification = allocator.allocate<unsigned char>();
		new_asset->baseMat = allocator.allocate<target::DObjAnimMat>();
		new_asset->baseMat[0].quat[3] = 1.0f;
		new_asset->baseMat[0].transWeight = 2.0f;
		new_asset->boneInfo = allocator.allocate<target::XBoneInfo>();
	}

	int find_bone(const target::XModel* asset, const std::string& name)
	{
		for (auto i = 0; i < asset->numBones; i++)
		{
			if (name == SL_ConvertToString(asset->boneNames[i]))
			{
				return i;
			}
		}

		return -1;
	}

	bone_rig::transform attach(target::XModel* new_asset, const target::XModel* part, const int parent, const placement& place, const shown state, utils::memory::allocator& allocator)
	{
		const auto count = new_asset->numBones;
		const auto total = count + part->numBones;
		const auto roots = static_cast<std::size_t>(part->numRootBones);
		if ((roots != 1 && state != shown::always) || total > max_bones)
		{
			throw std::runtime_error(std::format("\"{}\" has {} root bones and makes {} bones, H1 allows {}", part->name, part->numRootBones, total, max_bones));
		}

		const bone_rig::transform own_place{get_rotation(place.angles), {place.position[0], place.position[1], place.position[2]}};
		const auto offset = state == shown::ads ? hidden_distance : 0.0f; // the ADS anims move it back
		std::vector<unsigned char> distances;
		std::vector<target::XModelAngle> angles;
		std::vector<target::XModelTagPos> positions;
		for (auto i = 0u; i < roots; i++)
		{
			const auto root = i == 0 ? own_place : bone_rig::compose(own_place, get_transform(part->baseMat[i]));
			distances.emplace_back(static_cast<unsigned char>(count + i - parent));
			angles.push_back({QuatInt16::ToInt16(root.rotation.v[0]), QuatInt16::ToInt16(root.rotation.v[1]), QuatInt16::ToInt16(root.rotation.v[2]), QuatInt16::ToInt16(root.rotation.v[3])});
			positions.push_back({root.position.v[0] - offset, root.position.v[1], root.position.v[2]});
		}

		const auto children = static_cast<std::size_t>(count - new_asset->numRootBones);
		const auto part_children = part->numBones - roots;
		append(new_asset->parentList, children, distances.data(), roots, allocator);
		append(new_asset->parentList, children + roots, part->parentList, part_children, allocator);
		append(new_asset->tagAngles, children, angles.data(), roots, allocator);
		append(new_asset->tagAngles, children + roots, part->tagAngles, part_children, allocator);
		append(new_asset->tagPositions, children, positions.data(), roots, allocator);
		append(new_asset->tagPositions, children + roots, part->tagPositions, part_children, allocator);
		append(new_asset->boneNames, count, part->boneNames, part->numBones, allocator);
		append(new_asset->partClassification, count, part->partClassification, part->numBones, allocator);
		const auto placed = bone_rig::compose(get_transform(new_asset->baseMat[parent]), own_place);
		append(new_asset->baseMat, count, part->baseMat, part->numBones, allocator);
		for (auto i = static_cast<int>(count); i < total; i++)
		{
			auto& mat = new_asset->baseMat[i];
			const auto base = bone_rig::compose(placed, get_transform(mat));
			std::ranges::copy(base.rotation.v, mat.quat);
			std::ranges::copy(base.position.v, mat.trans);
		}

		append(new_asset->boneInfo, count, part->boneInfo, part->numBones, allocator);
		new_asset->numBones = static_cast<unsigned char>(total);
		return placed;
	}
}
