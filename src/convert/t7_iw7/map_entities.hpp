#pragma once

namespace zonetool::t7
{
	namespace converter::iw7::map_entities
	{
		struct key_value
		{
			std::string key;
			std::string value;
			bool quoted = true;
		};

		struct entity
		{
			std::vector<key_value> keys;

			const std::string* get(const std::string& key) const
			{
				for (const auto& kv : this->keys)
				{
					if (kv.key == key)
					{
						return &kv.value;
					}
				}
				return nullptr;
			}

			bool is(const std::string& key, const std::string& value) const
			{
				const auto* v = this->get(key);
				return v && *v == value;
			}

			void set(const std::string& key, const std::string& value)
			{
				for (auto& kv : this->keys)
				{
					if (kv.key == key)
					{
						kv.value = value;
						return;
					}
				}
				this->keys.push_back({ key, value, true });
			}

			void erase(const std::string& key)
			{
				std::erase_if(this->keys, [&](const auto& kv) { return kv.key == key; });
			}
		};

		std::vector<entity> parse(const std::string& text);
		std::string write(const std::vector<entity>& ents);

		void set_path_nodes(std::vector<entity> nodes);

		void set_script_models(std::vector<entity> models);

		void set_light_entities(std::vector<entity> lights);

		void keep_spawnable(std::vector<entity>& ents);
	}
}
