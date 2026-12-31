#include <std_include.hpp>
#include "siege_props.hpp"
#include "xmodel.hpp"
#include "xmodel/skeleton.hpp"
#include "mapents/entities.hpp"
#include "scripts/scene_player.hpp"

#include <formats/cast/bone_rig.hpp>
#include <h1/assets/xanim.hpp>
#include <iw7_h1/assets/rig/xanim_tracks.hpp>
#include <t7_iw7/map_common.hpp>
#include <t7_iw7/map_entities.hpp>
#include <t7_iw7/assets/xmodel.hpp>
#include <t7_iw7/assets/xmodel_mesh.hpp>

#include <complex>
#include <numbers>

namespace zonetool::t7::converter::h1::siege_props
{
	namespace
	{
		namespace stage = zonetool::t7::converter::iw7;
		namespace skeleton = xmodel::skeleton;
		namespace tracks = zonetool::iw7::converter::h1::xanim_tracks;

		using vec3 = std::array<float, 3>;
		using vec4 = std::array<float, 4>;

		constexpr auto frames_per_second = 30.0f;
		constexpr std::size_t max_anims = 208; // H1 has 255 for the map and the game (1.15 0x90D50)
		constexpr std::size_t max_props = 360; // H1 sends 1024 entities (1.15 0x55C9D0), a full lobby on Evac needs 540
		constexpr std::size_t skeleton_size = 262128; // of all objects in a frame (1.15 0x343200)
		constexpr std::size_t match_size = 128000; // 18 players on Evac beside its scene models
		constexpr std::size_t bone_size = 32;
		constexpr std::size_t max_rig_bones = 126;
		constexpr auto good_share = 0.95f; // of the motion, in the vertex shader

		std::vector<std::unique_ptr<sway>> props;
		std::vector<placed_sway> placed;
		std::unordered_set<const GfxStaticModelDrawInst*> animated;
		std::unordered_map<const SAnim*, skeleton::bone_map> rigs; // to_bo3 are the bones that stay
		bool is_read;

		bool is_loaded(const SAnim* anim)
		{
			if (!anim || !anim->name || !anim->uncompressed || !anim->uncompressed->stream.data)
			{
				return false;
			}

			const auto& frames = *anim->uncompressed;
			const auto fits = [&](const std::uint32_t offset, const std::uint64_t size) { return offset + size <= frames.dataSize; };
			const auto stream_size = static_cast<std::uint64_t>(frames.frameCount) * frames.boneCount * sizeof(std::uint16_t) * 4;
			return frames.dataSize <= frames.stream.dataSize && frames.boneCount && frames.frameCount > 1
				&& frames.rotationFormat == DXGI_FORMAT_R16G16B16A16_FLOAT && frames.translationFormat == DXGI_FORMAT_R16G16B16A16_FLOAT
				&& frames.rotationRowSize == frames.boneCount * sizeof(std::uint16_t) * 4 && frames.translationRowSize == frames.rotationRowSize
				&& fits(frames.pivotOffset, frames.boneCount * sizeof(vec4)) && fits(frames.rotationOffset, stream_size) && fits(frames.translationOffset, stream_size);
		}

		vec3 get_pivot(const SAnimUnknown8& frames, const std::uint32_t bone)
		{
			vec3 pivot{};
			std::memcpy(pivot.data(), frames.stream.data + frames.pivotOffset + bone * sizeof(vec4), sizeof(pivot));
			return pivot;
		}

		vec4 get_key(const SAnimUnknown8& frames, const std::uint32_t offset, const std::uint32_t bone, const std::uint32_t frame)
		{
			std::array<std::uint16_t, 4> key{};
			std::memcpy(key.data(), frames.stream.data + offset + (static_cast<std::size_t>(frame) * frames.boneCount + bone) * sizeof(key), sizeof(key));
			vec4 result{};
			std::ranges::transform(key, result.begin(), [](const std::uint16_t value) { return half_float::half_to_float(value); });
			return result;
		}

		std::vector<float> get_radii(const XModel* model, const SAnimUnknown8& frames) // of the mesh around each pivot
		{
			std::vector<float> radii(frames.boneCount);
			for (const auto& mesh : stage::xmodel::lod_meshes(model) | std::views::keys)
			{
				stage::xmodel_mesh::for_each_vertex(mesh, [&](const float* xyz, const stage::xmodel_mesh::vertex_bones& vertex)
				{
					for (const auto bone : std::span(vertex.bone).first(vertex.count))
					{
						if (bone < radii.size())
						{
							const auto pivot = get_pivot(frames, bone);
							radii[bone] = std::max(radii[bone], std::hypot(xyz[0] - pivot[0], xyz[1] - pivot[1], xyz[2] - pivot[2]));
						}
					}
				});
			}

			return radii;
		}

		class rig_reducer // bones whose mesh stays in place when it follows another bone
		{
		public:
			rig_reducer(const XModel* model, const SAnimUnknown8& frames)
				: bone_count_(frames.boneCount)
			{
				constexpr auto max_poses = 60u;
				constexpr auto max_neighbors = 100u;
				const auto radii = get_radii(model, frames);
				const auto pose_count = std::min(frames.frameCount, max_poses);
				std::vector<vec3> pivots;
				std::vector<bone_rig::transform> poses;
				for (auto bone = 0u; bone < this->bone_count_; bone++)
				{
					pivots.emplace_back(get_pivot(frames, bone));
					for (auto i = 0u; i < pose_count; i++)
					{
						const auto frame = i * frames.frameCount / pose_count;
						const auto rotation = get_key(frames, frames.rotationOffset, bone, frame);
						const auto move = get_key(frames, frames.translationOffset, bone, frame);
						const auto length = std::sqrt(std::inner_product(rotation.begin(), rotation.end(), rotation.begin(), 0.0f));
						auto& pose = poses.emplace_back();
						for (auto axis = 0; axis < 4; axis++)
						{
							pose.rotation.v[axis] = rotation[axis] / length;
						}

						pose.position = {{pivots[bone][0] + move[0], pivots[bone][1] + move[1], pivots[bone][2] + move[2]}};

						const auto& first = poses[poses.size() - i - 1];
						const auto cosine = std::abs(std::inner_product(first.rotation.v, first.rotation.v + 4, pose.rotation.v, 0.0f));
						this->motion_ = std::max(this->motion_, std::hypot(pose.position.v[0] - first.position.v[0], pose.position.v[1] - first.position.v[1],
							pose.position.v[2] - first.position.v[2]) + radii[bone] * 2.0f * std::sqrt(1.0f - std::min(cosine * cosine, 1.0f)));
					}
				}

				const auto pivot_distance = [&](const unsigned int a, const unsigned int b)
				{
					return std::hypot(pivots[a][0] - pivots[b][0], pivots[a][1] - pivots[b][1], pivots[a][2] - pivots[b][2]);
				};
				this->followers_.resize(this->bone_count_);
				for (auto bone = 0u; bone < this->bone_count_; bone++)
				{
					std::vector<unsigned int> neighbors(this->bone_count_);
					std::iota(neighbors.begin(), neighbors.end(), 0u);
					const auto count = std::min(max_neighbors, this->bone_count_);
					std::ranges::partial_sort(neighbors, neighbors.begin() + count, {}, [&](const unsigned int other) { return pivot_distance(bone, other); });
					for (const auto leader : std::span(neighbors).first(count))
					{
						auto error = 0.0f;
						for (auto corner = 0; corner < 7 && leader != bone; corner++)
						{
							cast::vec3_t offset{};
							if (corner)
							{
								offset.v[(corner - 1) / 2] = corner % 2 ? radii[bone] : -radii[bone];
							}

							cast::vec3_t from_leader{};
							for (auto axis = 0; axis < 3; axis++)
							{
								from_leader.v[axis] = pivots[bone][axis] + offset.v[axis] - pivots[leader][axis];
							}

							for (auto i = 0u; i < pose_count; i++)
							{
								const auto own = bone_rig::to_world(poses[bone * pose_count + i], offset);
								const auto led = bone_rig::to_world(poses[leader * pose_count + i], from_leader);
								error = std::max(error, bone_rig::length(bone_rig::sub(own, led)));
							}
						}

						this->followers_[leader].emplace_back(bone, error);
					}
				}
			}

			float get_motion() const // in units
			{
				return this->motion_;
			}

			skeleton::bone_map reduce(const float max_error) const
			{
				std::vector<int> leaders(this->bone_count_, -1);
				skeleton::bone_map bones;
				for (auto left = static_cast<std::size_t>(this->bone_count_); left;)
				{
					const auto count_free = [&](const unsigned int leader)
					{
						return std::ranges::count_if(this->followers_[leader], [&](const auto& follower) { return follower.second <= max_error && leaders[follower.first] < 0; });
					};
					auto best = 0u;
					auto best_count = std::ptrdiff_t{};
					for (auto leader = 0u; leader < this->bone_count_; leader++)
					{
						if (const auto count = count_free(leader); count > best_count)
						{
							best = leader;
							best_count = count;
						}
					}

					for (const auto& [bone, error] : this->followers_[best])
					{
						if (error <= max_error && leaders[bone] < 0)
						{
							leaders[bone] = static_cast<int>(bones.to_bo3.size());
							left--;
						}
					}

					bones.to_bo3.emplace_back(static_cast<std::uint16_t>(best));
				}

				std::ranges::transform(leaders, std::back_inserter(bones.to_iw7), [](const int leader) { return static_cast<std::uint16_t>(leader); });
				return bones;
			}

		private:
			std::uint32_t bone_count_;
			float motion_ = 0.0f;
			std::vector<std::vector<std::pair<unsigned int, float>>> followers_; // with their error in units
		};

		class wave_fit // the strongest waves of an animation, as one motion that grows from the fixed end to the loose one
		{
		public:
			wave_fit(const XModel* model, const SAnimUnknown8& frames)
			{
				this->wind_.motion = shader_join::wind_motion::sway;
				const auto radii = get_radii(model, frames);
				const auto wave_count = std::min(max_waves, (frames.frameCount - 1) / 2);
				for (auto bone = 0u; bone < frames.boneCount; bone++)
				{
					if (radii[bone] > 0.0f)
					{
						this->add_bone(frames, bone, wave_count);
					}
				}

				this->fit(wave_count, static_cast<float>(frames.frameCount) / frames_per_second);
			}

			const shader_join::vertex_wind& get() const
			{
				return this->wind_;
			}

			float get_share() const // of the motion that the waves have
			{
				return this->energy_ > 0.0f ? this->kept_ / this->energy_ : 0.0f;
			}

		private:
			using number = std::complex<float>;
			using wave = std::array<number, 3>;

			struct moving_bone
			{
				vec3 pivot;
				vec3 rest;
				std::vector<wave> waves;
				float energy;
			};

			struct reach
			{
				vec4 plane;
				bool curved;
			};

			static constexpr auto max_waves = 12u;

			std::vector<moving_bone> bones_;
			shader_join::vertex_wind wind_{};
			float energy_ = 0.0f;
			float kept_ = 0.0f;

			void add_bone(const SAnimUnknown8& frames, const std::uint32_t index, const std::uint32_t wave_count)
			{
				moving_bone bone{.pivot = get_pivot(frames, index), .waves = std::vector<wave>(wave_count)};
				const auto scale = 1.0f / static_cast<float>(frames.frameCount);
				for (auto frame = 0u; frame < frames.frameCount; frame++)
				{
					const auto move = get_key(frames, frames.translationOffset, index, frame);
					for (auto axis = 0; axis < 3; axis++)
					{
						bone.rest[axis] += move[axis] * scale;
						bone.energy += move[axis] * move[axis] * scale;
						for (auto i = 0u; i < wave_count; i++)
						{
							bone.waves[i][axis] += std::polar(2.0f * scale * move[axis], -2.0f * std::numbers::pi_v<float> * static_cast<float>((i + 1) * frame) * scale);
						}
					}
				}

				this->energy_ += bone.energy;
				this->bones_.push_back(std::move(bone));
			}

			reach get_reach(const vec3& direction, const bool curved) const
			{
				auto low = FLT_MAX, high = -FLT_MAX;
				for (const auto& bone : this->bones_)
				{
					const auto place = std::inner_product(direction.begin(), direction.end(), bone.pivot.begin(), 0.0f);
					low = std::min(low, place);
					high = std::max(high, place);
				}

				const auto length = std::max(high - low, 0.01f);
				return {{direction[0] / length, direction[1] / length, direction[2] / length, -low / length}, curved};
			}

			static float get_weight(const reach& reach, const moving_bone& bone, float* place = nullptr)
			{
				const auto weight = std::inner_product(bone.pivot.begin(), bone.pivot.end(), reach.plane.begin(), reach.plane[3]);
				if (place)
				{
					*place = weight;
				}

				return reach.curved ? weight * weight : weight;
			}

			float fit_wave(const reach& reach, const std::uint32_t index, const float lag, wave& result) const // the energy that it takes
			{
				result = {};
				auto total = 0.0f;
				for (const auto& bone : this->bones_)
				{
					float place;
					const auto weight = get_weight(reach, bone, &place);
					const auto turned = std::polar(weight, lag * place);
					total += weight * weight;
					for (auto axis = 0; axis < 3; axis++)
					{
						result[axis] += turned * bone.waves[index][axis];
					}
				}

				auto energy = 0.0f;
				for (auto& value : result)
				{
					value /= std::max(total, 1e-6f);
					energy += std::norm(value) * total / 2.0f;
				}

				return energy;
			}

			float fit_rest(const reach& reach, vec3& result) const
			{
				result = {};
				auto total = 0.0f;
				for (const auto& bone : this->bones_)
				{
					const auto weight = get_weight(reach, bone);
					total += weight * weight;
					for (auto axis = 0; axis < 3; axis++)
					{
						result[axis] += weight * bone.rest[axis];
					}
				}

				auto energy = 0.0f;
				for (auto& value : result)
				{
					value /= std::max(total, 1e-6f);
					energy += value * value * total;
				}

				return energy;
			}

			void fit(const std::uint32_t wave_count, const float duration)
			{
				constexpr auto lag_step = 0.35f;
				constexpr auto lag_steps = 18;
				for (auto side = 0; side < 6; side++)
				{
					vec3 direction{};
					direction[side / 2] = side % 2 ? 1.0f : -1.0f;
					for (const auto curved : {false, true})
					{
						const auto reach = this->get_reach(direction, curved);
						struct candidate
						{
							float energy;
							shader_join::sway_wave wave;
						};
						std::vector<candidate> candidates;
						for (auto i = 0u; i < wave_count; i++)
						{
							candidate best{};
							for (auto step = -lag_steps; step <= lag_steps; step++)
							{
								wave values;
								const auto lag = lag_step * static_cast<float>(step);
								if (const auto energy = this->fit_wave(reach, i, lag, values); energy > best.energy)
								{
									best = {energy, {2.0f * std::numbers::pi_v<float> * static_cast<float>(i + 1) / duration, lag}};
									for (auto axis = 0; axis < 3; axis++)
									{
										best.wave.cosine[axis] = values[axis].real();
										best.wave.sine[axis] = -values[axis].imag();
									}
								}
							}

							candidates.push_back(best);
						}

						std::ranges::sort(candidates, std::greater{}, &candidate::energy);
						candidates.resize(this->wind_.sways.size());
						vec3 rest;
						auto energy = this->fit_rest(reach, rest);
						for (const auto& candidate : candidates)
						{
							energy += candidate.energy;
						}

						if (energy > this->kept_)
						{
							this->kept_ = energy;
							this->wind_.reach = reach.plane;
							this->wind_.curved = curved;
							this->wind_.rest = rest;
							std::ranges::transform(candidates, this->wind_.sways.begin(), &candidate::wave);
						}
					}
				}
			}
		};

		std::unordered_map<std::string, shader_join::vertex_wind> swaying; // by the name of the model

		std::string_view get_name(const XModel* model)
		{
			return model->name[0] == ',' ? model->name + 1 : model->name;
		}

		std::unordered_map<const SAnim*, rig_reducer> reducers;

		void set_rig(const XModel* model, const SAnim* anim, const float allowed_error)
		{
			auto& bones = rigs[anim];
			const auto& frames = *anim->uncompressed;
			if (allowed_error <= 0.0f && frames.boneCount <= max_rig_bones + 1)
			{
				bones.to_iw7.resize(frames.boneCount);
				std::iota(bones.to_iw7.begin(), bones.to_iw7.end(), std::uint16_t{});
				bones.to_bo3 = bones.to_iw7;
				return;
			}

			const auto& reducer = reducers.at(anim);
			auto max_error = std::max(allowed_error, 0.125f);
			for (bones = reducer.reduce(max_error); bones.to_bo3.size() > max_rig_bones; bones = reducer.reduce(max_error))
			{
				max_error *= 1.25f;
			}
		}

		std::string get_scale_suffix(const float scale)
		{
			return scale == 1.0f ? "" : std::format("_s{}", std::lround(scale * 1000.0f));
		}

		std::string dump_anim(const SAnim* anim, const sway& prop, const std::string& name)
		{
			const auto& frames = *anim->uncompressed;
			const auto& bones = rigs.at(anim).to_bo3;
			std::vector<tracks::bone_track> moves;
			for (auto i = 0u; i < bones.size(); i++)
			{
				auto& move = moves.emplace_back();
				move.name = SL_ConvertToString(prop.bone_names[i + 1]);
				vec4 previous{0.0f, 0.0f, 0.0f, 1.0f};
				for (auto frame = 0u; frame <= frames.frameCount; frame++) // the last key is the first one again
				{
					const auto rotation = get_key(frames, frames.rotationOffset, bones[i], frame % frames.frameCount);
					const auto translation = get_key(frames, frames.translationOffset, bones[i], frame % frames.frameCount);
					const auto length = std::sqrt(std::inner_product(rotation.begin(), rotation.end(), rotation.begin(), 0.0f));
					const auto sign = std::inner_product(rotation.begin(), rotation.end(), previous.begin(), 0.0f) < 0.0f ? -1.0f : 1.0f;
					auto& turn = move.rotation.emplace_back(frame, cast::quat_t{}).second;
					std::ranges::transform(rotation, turn.v, [&](const float value) { return value * sign / length; });
					std::ranges::transform(rotation, previous.begin(), [&](const float value) { return value * sign; });
					move.translation.emplace_back(frame, bone_rig::scale({{translation[0], translation[1], translation[2]}}, prop.scale)); // H1 adds the rest position
				}
			}

			utils::memory::allocator allocator;
			target::XAnimParts parts{};
			parts.name = name.data();
			parts.numframes = static_cast<unsigned short>(frames.frameCount);
			parts.flags = target::ANIM_LOOP;
			parts.framerate = frames_per_second;
			parts.frequency = frames_per_second / static_cast<float>(frames.frameCount);
			tracks::encode(&parts, moves, allocator);
			target::xanim_parts::dump(&parts);
			add_csv_row("xanim", name);
			return name;
		}

		bool add_bone_bounds(const XModel* model, const skeleton::bone_map& bones, sway& prop)
		{
			auto is_valid = true;
			for (const auto& mesh : stage::xmodel::lod_meshes(model) | std::views::keys)
			{
				stage::xmodel_mesh::for_each_vertex(mesh, [&](const float* xyz, const stage::xmodel_mesh::vertex_bones& vertex)
				{
					for (const auto index : std::span(vertex.bone).first(vertex.count))
					{
						if (index >= bones.to_iw7.size())
						{
							is_valid = false;
							return;
						}

						const auto bone = bones.to_iw7[index] + 1u;
						auto& info = prop.bone_info[bone];
						auto distance = 0.0f;
						for (auto axis = 0; axis < 3; axis++)
						{
							const auto local = xyz[axis] * prop.scale - prop.base_mats[bone].trans[axis];
							info.bounds[0][axis] = std::min(info.bounds[0][axis], local);
							info.bounds[1][axis] = std::max(info.bounds[1][axis], local);
							distance += local * local;
						}

						info.radiusSquared = std::max(info.radiusSquared, distance);
					}
				});
			}

			return is_valid;
		}

		std::unique_ptr<sway> make(const XModel* model, const SAnim* anim, const float scale)
		{
			auto prop = std::make_unique<sway>();
			const auto& frames = *anim->uncompressed;
			const auto& bones = rigs.at(anim);
			prop->scale = scale;
			prop->bone_names.emplace_back(static_cast<ScrString_t>(SL_GetString("tag_origin")));
			auto& root = prop->base_mats.emplace_back();
			root.quat[3] = 1.0f;
			root.transWeight = 2.0f;
			prop->bone_info.emplace_back();
			for (auto bone = 0u; bone < bones.to_bo3.size(); bone++)
			{
				prop->bone_names.emplace_back(static_cast<ScrString_t>(SL_GetString(std::format("siege_{}", bone).data())));
				prop->parents.emplace_back(static_cast<unsigned char>(bone + 1));
				prop->angles.push_back({.w = 0x3C00}); // half float 1.0
				auto& mat = prop->base_mats.emplace_back();
				mat.quat[3] = 1.0f;
				mat.transWeight = 2.0f;
				const auto pivot = get_pivot(frames, bones.to_bo3[bone]);
				auto& info = prop->bone_info.emplace_back();
				for (auto axis = 0; axis < 3; axis++)
				{
					mat.trans[axis] = pivot[axis] * scale;
					prop->positions.emplace_back(mat.trans[axis]);
					info.bounds[0][axis] = FLT_MAX;
					info.bounds[1][axis] = -FLT_MAX;
				}
			}

			if (!add_bone_bounds(model, bones, *prop))
			{
				ZONETOOL_WARNING("static model \"%s\" does not move, \"%s\" has only %u bones", model->name, anim->name, frames.boneCount);
				return nullptr;
			}

			for (auto& info : prop->bone_info)
			{
				if (info.bounds[0][0] > info.bounds[1][0])
				{
					std::memset(info.bounds, 0, sizeof(info.bounds));
				}
			}

			const auto* base_name = model->name[0] == ',' ? model->name + 1 : model->name;
			prop->name = std::format("{}_{}{}", base_name, frames.boneCount, get_scale_suffix(scale));
			auto& result = prop->model;
			result = *model;
			result.name = prop->name.data();
			result.numBones = static_cast<byte>(prop->bone_names.size());
			result.numRootBones = 1; // H1 puts the others at the origin (0x14051C430)
			result.numCosmeticBones = 0;
			result.boneNames = prop->bone_names.data();
			result.parentList = prop->parents.data();
			result.tagAngles = prop->angles.data();
			result.tagPositions = reinterpret_cast<decltype(result.tagPositions)>(prop->positions.data());
			result.partClassification = nullptr;
			result.baseMat = prop->base_mats.data();
			result.boneInfo = prop->bone_info.data();
			result.collSurfs = nullptr;
			result.numCollSurfs = 0;
			result.contents = {};
			result.collLod = nullptr;
			result.numCollmaps = 0;
			result.collmaps = nullptr;
			result.physPreset = nullptr;
			result.physConstraints = nullptr;
			result.numSubmodels = 0;
			result.submodels = nullptr;
			result.radius *= scale;
			std::ranges::transform(result.averageTriArea, result.averageTriArea, [&](const float area) { return area * scale * scale; });
			for (auto axis = 0; axis < 3; axis++)
			{
				result.mins[axis] = std::min(model->mins[axis], anim->mins[axis]) * scale;
				result.maxs[axis] = std::max(model->maxs[axis], anim->maxs[axis]) * scale;
			}

			prop->model_name = xmodel::use_with_root(&result, scale, bones);
			return prop;
		}

		float spawn_distance(const std::vector<vec3>& spawns, const float* origin)
		{
			auto nearest = FLT_MAX;
			for (const auto& spawn : spawns)
			{
				nearest = std::min(nearest, std::hypot(spawn[0] - origin[0], spawn[1] - origin[1], spawn[2] - origin[2]));
			}

			return nearest;
		}

		class view_load // the bones in each view, H1 poses only what a view shows (1.15 0x65D0AF)
		{
		public:
			view_load(const std::vector<vec3>& spawns)
				: spawns_(spawns), bones_(spawns.size() * view_count)
			{
			}

			bool add(const float* origin, const float radius, const std::size_t bones, const std::size_t max_bones)
			{
				std::vector<std::size_t> shown;
				for (std::size_t spawn = 0; spawn < this->spawns_.size(); spawn++)
				{
					const auto x = origin[0] - this->spawns_[spawn][0];
					const auto y = origin[1] - this->spawns_[spawn][1];
					const auto distance = std::hypot(x, y);
					const auto half_width = distance > radius ? std::asin(radius / distance) : std::numbers::pi_v<float>;
					for (auto view = 0; view < view_count; view++)
					{
						const auto turn = std::remainder(std::atan2(y, x) - static_cast<float>(view) * 2.0f * std::numbers::pi_v<float> / view_count, 2.0f * std::numbers::pi_v<float>);
						if (std::abs(turn) <= half_view + half_width)
						{
							shown.emplace_back(spawn * view_count + view);
						}
					}
				}

				if (std::ranges::any_of(shown, [&](const std::size_t view) { return this->bones_[view] + bones > max_bones; }))
				{
					return false;
				}

				for (const auto view : shown)
				{
					this->bones_[view] += bones;
				}

				return true;
			}

			std::size_t get_most_bones() const
			{
				return this->bones_.empty() ? 0 : std::ranges::max(this->bones_);
			}

		private:
			static constexpr auto view_count = 24;
			static constexpr auto half_view = 1.05f; // cg_fov 90 on a wide screen

			std::vector<vec3> spawns_;
			std::vector<std::size_t> bones_;
		};

		void add_objects(const map_source& source, view_load& load) // scenes and script models
		{
			constexpr auto unlimited = std::numeric_limits<std::size_t>::max();
			std::unordered_set<const XModel*> unplaced;
			for (const auto& ent : stage::map_entities::parse(source.map_ents ? source.map_ents->entityString : ""))
			{
				const auto is_unplaced = ent.is(mapents::scripted_scene_key, mapents::unplaced_scene); // its scenes share their models
				std::unordered_map<std::string, const XModel*> objects;
				for (const auto& spawn : scripts::scene_player::spawns(ent))
				{
					objects.emplace(spawn.name, spawn.model);
				}

				vec3 origin{};
				const auto* place = ent.get("origin");
				const auto is_placed = place && !is_unplaced && std::sscanf(place->data(), "%f %f %f", &origin[0], &origin[1], &origin[2]) == 3;
				const auto add = [&](const XModel* model, const std::size_t bones)
				{
					load.add(origin.data(), is_placed ? std::min(model->radius, 200.0f) : FLT_MAX, bones, unlimited); // the radius of a bird holds its whole flight
				};
				for (const auto* model : objects | std::views::values)
				{
					if (model && (!is_unplaced || unplaced.insert(model).second))
					{
						add(model, xmodel::count_scene_bones(model));
					}
				}

				const auto* name = ent.is("classname", "script_model") ? ent.get("model") : nullptr;
				if (const auto* model = name ? stage::find_asset<XModel>(ASSET_TYPE_XMODEL, name->data()) : nullptr)
				{
					add(model, model->numBones);
				}
			}
		}

		const XModel* find_model(const GfxStaticModelDrawInst& inst)
		{
			return inst.model->name[0] == ',' ? stage::find_asset<XModel>(ASSET_TYPE_XMODEL, inst.model->name + 1) : inst.model;
		}

		void read(const map_source& source)
		{
			const auto* world = source.gfx_world;
			std::unordered_map<unsigned int, const GfxStaticModelDrawInst*> instances;
			for (const auto& inst : std::span(world->dpvs.smodelDrawInsts, world->dpvs.smodelCount))
			{
				if (inst.model && inst.model->name && !inst.hidden && !inst.numPosedBones)
				{
					instances.emplace(inst.smid, &inst);
				}
			}

			const std::span all_entries(world->siegeAnimsAutoPlay, world->siegeAnimsAutoPlay ? world->numSiegeAnimsAutoPlay : 0);
			std::vector entries(all_entries.begin(), all_entries.end());
			const auto find_anim = [&](const auto& entry) -> const SAnim*
			{
				const auto* anim = entry.worldSanimIndex < world->numSiegeAnims ? world->siegeAnims[entry.worldSanimIndex] : nullptr;
				return is_loaded(anim) ? anim : nullptr;
			};
			const auto count_bones = [&](const auto& entry) -> std::size_t
			{
				const auto rig = rigs.find(find_anim(entry));
				return rig == rigs.end() ? 0 : rig->second.to_bo3.size() + 2; // the root and the head of the skeleton
			};
			constexpr auto max_bones = (skeleton_size / 5 * 4 - match_size) / bone_size; // leaves a fifth of the skeleton memory free
			const auto spawns = mapents::find_spawns(source);
			view_load objects(spawns);
			add_objects(source, objects);
			std::map<const SAnim*, const XModel*> moved;
			std::map<const SAnim*, wave_fit> fits;
			for (const auto& entry : entries)
			{
				const auto inst = instances.find(entry.smid);
				const auto* anim = find_anim(entry);
				const auto* model = inst == instances.end() ? nullptr : find_model(*inst->second);
				if (anim && model)
				{
					if (moved.emplace(anim, model).second)
					{
						reducers.try_emplace(anim, model, *anim->uncompressed);
						fits.try_emplace(anim, model, *anim->uncompressed);
					}
				}
			}

			const auto get_motion = [&](const auto& entry, const GfxStaticModelDrawInst& inst)
			{
				const auto reducer = reducers.find(find_anim(entry));
				return reducer == reducers.end() ? 0.0f : reducer->second.get_motion() * inst.placement.scale;
			};

			const auto get_lost_motion = [&](const auto& entry, const GfxStaticModelDrawInst& inst) // without bones
			{
				const auto fit = fits.find(find_anim(entry));
				return fit == fits.end() ? 0.0f : get_motion(entry, inst) * std::sqrt(std::max(1.0f - fit->second.get_share(), 0.0f));
			};

			std::map<std::string, std::pair<int, float>> still;
			for (const auto allowed_error : {0.0f, 0.25f, 0.5f, 1.0f, 1.5f, 2.0f})
			{
				for (const auto& [anim, model] : moved)
				{
					set_rig(model, anim, allowed_error);
				}

				entries.assign(all_entries.begin(), all_entries.end());
				std::ranges::stable_sort(entries, {}, [&](const auto& entry)
				{
					const auto inst = instances.find(entry.smid);
					return inst == instances.end() ? FLT_MAX : (spawn_distance(spawns, inst->second->placement.origin) + 200.0f)
						* static_cast<float>(count_bones(entry)) / std::max(get_lost_motion(entry, *inst->second), 0.01f);
				});

				auto load = objects;
				std::size_t kept = 0;
				auto is_full = false;
				still.clear();
				std::erase_if(entries, [&](const auto& entry)
				{
					const auto inst = instances.find(entry.smid);
					if (inst == instances.end() || !count_bones(entry))
					{
						return false;
					}

					const auto& placed_inst = *inst->second;
					const auto needs_bones = fits.at(find_anim(entry)).get_share() < good_share;
					if (needs_bones && kept < max_props && load.add(placed_inst.placement.origin, placed_inst.model->radius * placed_inst.placement.scale, count_bones(entry), max_bones))
					{
						kept++;
						return false;
					}

					is_full |= needs_bones && kept < max_props;
					auto& [count, motion] = still[placed_inst.model->name];
					count++;
					motion = std::max(motion, get_motion(entry, placed_inst));
					return true;
				});

				ZONETOOL_INFO("siege props: a view shows up to %zu bones of scenes, %zu with %zu moving props whose mesh may be %.2f units off, H1 has room for %zu",
					objects.get_most_bones(), load.get_most_bones(), kept, allowed_error, max_bones);
				if (!is_full)
				{
					break;
				}
			}

			reducers.clear();
			std::set<const SAnim*> waiting;
			for (const auto& entry : entries)
			{
				if (instances.contains(entry.smid) && entry.worldSanimIndex < world->numSiegeAnims && is_loaded(world->siegeAnims[entry.worldSanimIndex]))
				{
					waiting.insert(world->siegeAnims[entry.worldSanimIndex]);
				}
			}

			using key = std::tuple<const XModel*, const SAnim*, long>;
			std::map<key, const sway*> made;
			std::map<const SAnim*, std::map<long, std::string>> anim_names; // by scale
			std::size_t anim_count = 0;
			for (const auto& entry : entries)
			{
				const auto found = instances.find(entry.smid);
				const auto* anim = entry.worldSanimIndex < world->numSiegeAnims ? world->siegeAnims[entry.worldSanimIndex] : nullptr;
				if (found == instances.end())
				{
					ZONETOOL_WARNING("siege props: \"%s\" moves no static model, the model %u is hidden or posed", anim && anim->name ? anim->name : "", entry.smid);
					continue;
				}

				if (!is_loaded(anim))
				{
					ZONETOOL_WARNING("static model \"%s\" does not move, no loaded zone holds its animation \"%s\"", found->second->model->name, anim && anim->name ? anim->name : "");
					continue;
				}

				const auto& inst = *found->second;
				const auto* model = find_model(inst);
				const auto thousandths = std::lround(inst.placement.scale * 1000.0f);
				auto& scaled_names = anim_names[anim];
				if (!model || (scaled_names.empty() && anim_count >= max_anims))
				{
					ZONETOOL_WARNING("static model \"%s\" does not move, %s", inst.model->name, model ? "the map has too many animations for H1" : "its zone is not loaded");
					continue;
				}

				const auto [prop, is_new] = made.try_emplace({model, anim, thousandths});
				if (is_new)
				{
					if (auto made_prop = make(model, anim, static_cast<float>(thousandths) / 1000.0f); made_prop && !made_prop->model_name.empty())
					{
						waiting.erase(anim);
						if (!scaled_names.contains(thousandths) && (scaled_names.empty() || anim_count + waiting.size() < max_anims))
						{
							scaled_names[thousandths] = dump_anim(anim, *made_prop, anim->name + get_scale_suffix(made_prop->scale));
							anim_count++;
						}

						made_prop->anim = std::ranges::min_element(scaled_names, {}, [&](const auto& name) { return std::abs(name.first - thousandths); })->second;
						prop->second = props.emplace_back(std::move(made_prop)).get();
					}
				}

				if (!prop->second)
				{
					ZONETOOL_WARNING("static model \"%s\" does not move, its moving copy did not convert", model->name);
					continue;
				}

				placed.push_back({&inst, prop->second});
				animated.insert(&inst);
				instances.erase(found);
			}

			for (const auto& entry : all_entries) // they need no bones or H1 has no room for them
			{
				const auto found = instances.find(entry.smid);
				const auto* anim = find_anim(entry);
				const auto* model = found == instances.end() ? nullptr : find_model(*found->second);
				if (!anim || !model || swaying.contains(std::string(get_name(model))))
				{
					continue;
				}

				const auto& fit = fits.at(anim);
				swaying.emplace(get_name(model), fit.get());
				const auto& prop = still[found->second->model->name];
				ZONETOOL_INFO("siege props: %d of \"%s\" sway in the vertex shader with %.0f%% of the motion that BO3 has, up to %.1f units",
					prop.first, model->name, fit.get_share() * 100.0f, prop.second);
			}

			if (!placed.empty())
			{
				ZONETOOL_INFO("siege props: %zu static models move with %zu animations", placed.size(), anim_count);
			}
		}
	}

	std::size_t count_viewed_object_bones(const map_source& source)
	{
		view_load load(mapents::find_spawns(source));
		add_objects(source, load);
		return load.get_most_bones();
	}

	const std::vector<placed_sway>& find(const map_source& source)
	{
		if (!std::exchange(is_read, true) && source.gfx_world && has_module("models") && has_module("entities") && has_module("scripts"))
		{
			read(source);
		}

		return placed;
	}

	bool is_animated(const map_source& source, const GfxStaticModelDrawInst& inst)
	{
		find(source);
		return animated.contains(&inst);
	}

	const shader_join::vertex_wind* find_sway(const XModel* model)
	{
		const auto found = swaying.find(std::string(get_name(model)));
		return found == swaying.end() ? nullptr : &found->second;
	}

	std::vector<std::string> anims(const map_source& source)
	{
		std::set<std::string> names;
		for (const auto& prop : find(source))
		{
			names.insert(prop.prop->anim);
		}

		return {names.begin(), names.end()};
	}

	void clear()
	{
		props.clear();
		placed.clear();
		animated.clear();
		swaying.clear();
		rigs.clear();
		is_read = false;
	}
}
