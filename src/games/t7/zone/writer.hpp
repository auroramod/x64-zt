#pragma once

namespace zonetool::t7
{
	class zone_script_writer : public zone_writer
	{
	public:
		using zone_writer::zone_writer;

		void set_script_strings(const std::vector<std::uint32_t>& ids)
		{
			this->ids_ = ids;
			this->indices_.clear();
			for (std::size_t i = 0; i < ids.size(); i++)
			{
				this->indices_.try_emplace(ids[i], static_cast<std::uint32_t>(i));
			}
		}

		void set_collect_script_strings(const bool collect)
		{
			this->collect_ = collect;
		}

		const std::vector<std::uint32_t>& script_strings() const
		{
			return this->ids_;
		}

		template <typename T>
		void read_script_string(T& field)
		{
			static_assert(sizeof(T) <= sizeof(std::uint32_t));
			const auto output = this->data();
			const auto address = reinterpret_cast<const char*>(&field);
			if (address < output.data() || address >= output.data() + output.size())
			{
				return;
			}

			field = static_cast<T>(this->map_script_string(static_cast<std::uint32_t>(field)));
		}

		template <typename T>
		void read_script_strings(T* fields, const std::size_t count)
		{
			for (std::size_t i = 0; i < count; i++)
			{
				this->read_script_string(fields[i]);
			}
		}

		template <typename T>
		void read_script_string_array(T*& field, const std::size_t count)
		{
			if (const auto strings = this->read_array(field, 3, count))
			{
				this->read_script_strings(strings, count);
			}
		}

	private:
		std::vector<std::uint32_t> ids_;
		std::unordered_map<std::uint32_t, std::uint32_t> indices_;
		bool collect_{};

		std::uint32_t map_script_string(const std::uint32_t id)
		{
			if (const auto index = this->indices_.find(id); index != this->indices_.end())
			{
				return index->second;
			}

			if (!this->collect_)
			{
				throw std::runtime_error(std::format("script string \"{}\" is not in the zone list", SL_ConvertToString(id)));
			}

			const auto index = static_cast<std::uint32_t>(this->ids_.size());
			this->ids_.emplace_back(id);
			this->indices_.emplace(id, index);
			return index;
		}
	};
}
