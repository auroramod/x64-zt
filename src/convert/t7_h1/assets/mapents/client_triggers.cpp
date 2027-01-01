#include <std_include.hpp>
#include "client_triggers.hpp"
#include "../atmosphere.hpp"
#include "../atmosphere/fog.hpp"
#include "../sound.hpp"

namespace zonetool::t7::converter::h1::mapents::client_triggers
{
	namespace
	{
		class trigger_builder
		{
		public:
			trigger_builder(const map_source& source, const target::MapTriggers& triggers)
				: source_(source), triggers_(triggers)
			{
			}

			void add_rooms()
			{
				for (const auto& ent : read_source(this->source_))
				{
					const auto* room = ent.get("script_ambientroom");
					if (!room || !ent.is("targetname", "ambient_package"))
					{
						continue;
					}

					const auto hulls = this->read_hulls(ent);
					const auto zone = hulls.empty() ? std::nullopt : sound::use_room(this->source_, *room);
					if (zone)
					{
						const auto* priority = ent.get("script_ambientpriority");
						this->result_.push_back({target::CLIENT_TRIGGER_AUDIO, "", *zone, read_vector(ent.get("origin")), hulls, 0.0f,
							priority ? std::atoi(priority->data()) : 0});
					}
				}

				std::ranges::stable_sort(this->result_, std::ranges::greater{}, &client_trigger::priority); // the first trigger wins
			}

			void add_fog_volumes()
			{
				for (const auto& volume : atmosphere::fog::get_volumes(this->source_))
				{
					if (const auto hull = this->make_convex_hull(volume.planes))
					{
						this->result_.push_back({target::CLIENT_TRIGGER_VISIONSET, "", "", {}, {*hull}, volume.blend_time, 0, volume.vision});
					}
				}
			}

			void add_lightsets(const atmosphere::light_settings& settings)
			{
				std::map<std::string, std::size_t> lightsets;
				for (const auto& volume : settings.volumes)
				{
					const auto [entry, inserted] = lightsets.try_emplace(volume.lightset, this->result_.size());
					if (inserted)
					{
						this->result_.push_back({target::CLIENT_TRIGGER_LIGHTSET, volume.lightset, "", {}, {}, settings.blend_time, 0});
					}

					this->result_[entry->second].hulls.push_back(make_box(volume.mins, volume.maxs));
				}
			}

			void add_map_trigger(const atmosphere::light_settings& settings)
			{
				const auto type = (settings.volumes.empty() ? 0 : target::CLIENT_TRIGGER_LIGHTSET)
					| (sound::has_map_zone(this->source_) ? target::CLIENT_TRIGGER_AUDIO : 0);
				if (!type)
				{
					return;
				}

				if (this->result_.size() > 255)
				{
					ZONETOOL_WARNING("client triggers: %zu dropped, H1 holds 256", this->result_.size() - 255);
					this->result_.resize(255);
				}

				this->result_.push_back({type, settings.lightset, this->source_.map, {}, {make_box(world_mins, world_maxs)}, settings.blend_time, 0});
			}

			void write(target::ClientTriggers& converted, utils::memory::allocator& allocator) const
			{
				const auto count = this->result_.size();
				std::vector<target::TriggerHull> hulls;
				std::string strings;
				const auto add_string = [&](const std::string& text)
				{
					if (text.empty())
					{
						return static_cast<short>(-1);
					}

					const auto offset = static_cast<short>(strings.size());
					strings.append(text.data(), text.size() + 1);
					return offset;
				};
				const auto make_indices = [&]
				{
					auto* indices = allocator.allocate_array<short>(count);
					std::fill_n(indices, count, static_cast<short>(-1));
					return indices;
				};

				converted.trigger.count = static_cast<unsigned int>(count);
				converted.trigger.models = allocator.allocate_array<target::TriggerModel>(count);
				converted.triggerType = allocator.allocate_array<short>(count);
				converted.origins = allocator.allocate_array<target::vec3_t>(count);
				converted.scriptDelay = allocator.allocate_array<float>(count);
				converted.visionSetTriggers = make_indices();
				converted.lightSetTriggers = make_indices();
				converted.clutTriggers = make_indices();
				converted.audioTriggers = make_indices();
				converted.blendLookup = make_indices();
				converted.npcTriggers = make_indices();
				converted.contextTriggers = make_indices();
				converted.waterTriggers = make_indices();
				converted.unkTriggers = make_indices();
				for (std::size_t i = 0; i < count; i++)
				{
					const auto& trigger = this->result_[i];
					converted.trigger.models[i] = {1, static_cast<unsigned short>(trigger.hulls.size()), static_cast<unsigned short>(hulls.size())};
					hulls.insert(hulls.end(), trigger.hulls.begin(), trigger.hulls.end());
					converted.triggerType[i] = static_cast<short>(trigger.type);
					converted.visionSetTriggers[i] = add_string(trigger.type & target::CLIENT_TRIGGER_VISIONSET ? trigger.vision : "");
					converted.lightSetTriggers[i] = add_string(trigger.type & target::CLIENT_TRIGGER_LIGHTSET ? trigger.lightset : "");
					converted.audioTriggers[i] = add_string(trigger.type & target::CLIENT_TRIGGER_AUDIO ? trigger.audio : "");
					converted.scriptDelay[i] = trigger.delay;
					std::ranges::copy(trigger.origin, converted.origins[i]);
				}

				converted.trigger.hullCount = static_cast<unsigned int>(hulls.size());
				converted.trigger.hulls = allocator.allocate_array<target::TriggerHull>(hulls.size());
				std::ranges::copy(hulls, converted.trigger.hulls);
				converted.trigger.slabCount = static_cast<unsigned int>(this->slabs_.size());
				converted.trigger.slabs = allocator.allocate_array<target::TriggerSlab>(this->slabs_.size());
				std::ranges::copy(this->slabs_, converted.trigger.slabs);
				converted.triggerStringLength = static_cast<unsigned int>(strings.size());
				converted.triggerString = allocator.allocate_array<char>(strings.size());
				std::ranges::copy(strings, converted.triggerString);
			}

			std::size_t size() const
			{
				return this->result_.size();
			}

		private:
			static constexpr float world_mins[3]{-262144.0f, -262144.0f, -262144.0f};
			static constexpr float world_maxs[3]{262144.0f, 262144.0f, 262144.0f};

			static target::TriggerHull make_box(const float* mins, const float* maxs)
			{
				target::TriggerHull hull{};
				hull.contents = 1;
				for (auto axis = 0; axis < 3; axis++)
				{
					hull.bounds.midPoint[axis] = (mins[axis] + maxs[axis]) * 0.5f;
					hull.bounds.halfSize[axis] = (maxs[axis] - mins[axis]) * 0.5f;
				}

				return hull;
			}

			std::optional<target::TriggerHull> make_convex_hull(const std::vector<std::array<float, 4>>& planes)
			{
				if (planes.empty())
				{
					return make_box(world_mins, world_maxs);
				}

				const auto corners = find_corners(planes);
				if (corners.empty())
				{
					return std::nullopt;
				}

				float mins[3]{};
				float maxs[3]{};
				for (auto axis = 0; axis < 3; axis++)
				{
					const auto [low, high] = std::ranges::minmax(corners, {}, [&](const auto& corner) { return corner[axis]; });
					mins[axis] = low[axis];
					maxs[axis] = high[axis];
				}

				auto hull = make_box(mins, maxs);
				hull.firstSlab = static_cast<unsigned short>(this->slabs_.size());
				for (const auto& plane : planes)
				{
					if (std::max({std::fabs(plane[0]), std::fabs(plane[1]), std::fabs(plane[2])}) > 0.9999f)
					{
						continue;
					}

					const auto get_height = [&](const std::array<float, 3>& corner) { return corner[0] * plane[0] + corner[1] * plane[1] + corner[2] * plane[2]; };
					const auto low = get_height(*std::ranges::min_element(corners, {}, get_height));
					const auto high = -plane[3];
					this->slabs_.push_back({{plane[0], plane[1], plane[2]}, (low + high) * 0.5f, (high - low) * 0.5f});
					hull.slabCount++;
				}

				return hull;
			}

			static std::vector<std::array<float, 3>> find_corners(const std::vector<std::array<float, 4>>& planes)
			{
				const auto cross = [](const auto& a, const auto& b)
				{
					return std::array<double, 3>{static_cast<double>(a[1]) * b[2] - static_cast<double>(a[2]) * b[1],
						static_cast<double>(a[2]) * b[0] - static_cast<double>(a[0]) * b[2], static_cast<double>(a[0]) * b[1] - static_cast<double>(a[1]) * b[0]};
				};
				std::vector<std::array<float, 3>> corners;
				for (std::size_t i = 0; i < planes.size(); i++)
				{
					for (auto j = i + 1; j < planes.size(); j++)
					{
						for (auto k = j + 1; k < planes.size(); k++)
						{
							const auto a = cross(planes[j], planes[k]);
							const auto b = cross(planes[k], planes[i]);
							const auto c = cross(planes[i], planes[j]);
							const auto volume = a[0] * planes[i][0] + a[1] * planes[i][1] + a[2] * planes[i][2];
							if (std::fabs(volume) < 1e-6)
							{
								continue;
							}

							std::array<float, 3> corner{};
							for (auto axis = 0; axis < 3; axis++)
							{
								corner[axis] = static_cast<float>(-(a[axis] * planes[i][3] + b[axis] * planes[j][3] + c[axis] * planes[k][3]) / volume);
							}

							if (std::ranges::all_of(planes, [&](const auto& plane)
							{
								return corner[0] * plane[0] + corner[1] * plane[1] + corner[2] * plane[2] + plane[3] <= 0.5f;
							}))
							{
								corners.push_back(corner);
							}
						}
					}
				}

				return corners;
			}

			target::TriggerHull make_cylinder(const float radius, const float height)
			{
				const float mins[3]{-radius, -radius, 0.0f};
				const float maxs[3]{radius, radius, height};
				auto hull = make_box(mins, maxs);
				hull.firstSlab = static_cast<unsigned short>(this->slabs_.size());
				hull.slabCount = 2;
				constexpr auto diagonal = std::numbers::sqrt2_v<float> * 0.5f;
				this->slabs_.push_back({{diagonal, diagonal, 0.0f}, 0.0f, radius});
				this->slabs_.push_back({{diagonal, -diagonal, 0.0f}, 0.0f, radius});
				return hull;
			}

			std::vector<target::TriggerHull> read_hulls(const entity& ent)
			{
				if (const auto* radius = ent.get("radius"); radius && ent.is("classname", "trigger_radius"))
				{
					const auto* height = ent.get("height");
					return {this->make_cylinder(std::strtof(radius->data(), nullptr), height ? std::strtof(height->data(), nullptr) : 0.0f)};
				}

				const auto* model = ent.get("model");
				const auto index = model && model->starts_with('?') ? std::strtoul(model->data() + 1, nullptr, 10) : this->triggers_.count;
				if (index >= this->triggers_.count)
				{
					return {};
				}

				const auto& source_model = this->triggers_.models[index];
				std::vector<target::TriggerHull> hulls;
				for (const auto& source_hull : std::span(this->triggers_.hulls + source_model.firstHull, source_model.hullCount))
				{
					auto& hull = hulls.emplace_back(source_hull);
					hull.contents = 1;
					hull.firstSlab = static_cast<unsigned short>(this->slabs_.size());
					const auto* slabs = this->triggers_.slabs + source_hull.firstSlab;
					this->slabs_.insert(this->slabs_.end(), slabs, slabs + source_hull.slabCount);
				}

				return hulls;
			}

			const map_source& source_;
			const target::MapTriggers& triggers_;
			std::vector<client_trigger> result_;
			std::vector<target::TriggerSlab> slabs_;
		};
	}

	void convert(const map_source& source, target::MapEnts* converted, utils::memory::allocator& allocator)
	{
		const auto& settings = atmosphere::get_light_settings(source);
		trigger_builder builder(source, converted->trigger);
		builder.add_rooms();
		const auto rooms = builder.size();
		builder.add_fog_volumes();
		builder.add_lightsets(settings);
		builder.add_map_trigger(settings);
		if (builder.size())
		{
			builder.write(converted->clientTrigger, allocator);
		}

		ZONETOOL_INFO("client triggers: %zu ambient rooms, %zu in total with %u hulls", rooms, builder.size(), converted->clientTrigger.trigger.hullCount);
	}
}
