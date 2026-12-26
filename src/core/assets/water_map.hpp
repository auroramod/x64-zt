#pragma once

namespace zonetool::water_map
{
	template <typename T>
	std::size_t get_cell_count(const T* asset)
	{
		return static_cast<std::size_t>(asset->M) * asset->N;
	}

	template <typename T>
	void read(zone_reader& reader, T* asset, const std::int32_t image_type)
	{
		const auto count = get_cell_count(asset);
		reader.read_array(asset->H0X, 3, count);
		reader.read_array(asset->H0Y, 3, count);
		reader.read_array(asset->wTerm, 3, count);
		reader.read_asset(image_type, asset->image);
		reader.read_asset(image_type, asset->stagingImage);
	}

	template <typename T>
	void write(zone_base* zone, zone_buffer* buf, const T* data, const std::int32_t image_type)
	{
		const auto write_cells = [&](float* cells, float** dest)
		{
			if (cells)
			{
				buf->align(3);
				buf->write(cells, get_cell_count(data));
				buf->clear_pointer(dest);
			}
		};

		const auto dest = buf->write(const_cast<T*>(data));
		write_cells(data->H0X, &dest->H0X);
		write_cells(data->H0Y, &dest->H0Y);
		write_cells(data->wTerm, &dest->wTerm);
		dest->image = static_cast<decltype(dest->image)>(zone->get_asset_pointer(image_type, data->image->name));
		dest->stagingImage = static_cast<decltype(dest->stagingImage)>(zone->get_asset_pointer(image_type, data->stagingImage->name));
	}

	template <typename T>
	void load_depending(zone_base* zone, const T* data, const std::int32_t image_type)
	{
		zone->add_asset_of_type(image_type, data->image->name);
		zone->add_asset_of_type(image_type, data->stagingImage->name);
	}

	template <typename T>
	ordered_json dump(const T* asset)
	{
		ordered_json data;
		data["floatTime"] = asset->writable.floatTime;
		data["M"] = asset->M;
		data["N"] = asset->N;
		data["Lx"] = asset->Lx;
		data["Lz"] = asset->Lz;
		data["gravity"] = asset->gravity;
		data["windvel"] = asset->windvel;
		data["winddir"] = asset->winddir;
		data["amplitude"] = asset->amplitude;
		data["stagingImage"] = asset->stagingImage->name;

		auto cells = ordered_json::array();
		auto angular_speeds = ordered_json::array();
		for (std::size_t i = 0; i < get_cell_count(asset); i++)
		{
			cells.push_back({{"real", asset->H0X[i]}, {"imag", asset->H0Y[i]}});
			angular_speeds.push_back(asset->wTerm[i]);
		}

		data["complex"] = std::move(cells);
		data["wTerm"] = std::move(angular_speeds);
		return data;
	}

	template <typename T>
	T* parse(const json& data, const std::string& image_name, zone_memory* mem)
	{
		using image_t = std::remove_pointer_t<decltype(T::image)>;

		const auto asset = mem->allocate<T>();
		data.at("floatTime").get_to(asset->writable.floatTime);
		data.at("M").get_to(asset->M);
		data.at("N").get_to(asset->N);
		data.at("Lx").get_to(asset->Lx);
		data.at("Lz").get_to(asset->Lz);
		data.at("gravity").get_to(asset->gravity);
		data.at("windvel").get_to(asset->windvel);
		data.at("winddir").get_to(asset->winddir);
		data.at("amplitude").get_to(asset->amplitude);

		const auto count = get_cell_count(asset);
		asset->H0X = mem->allocate<float>(count);
		asset->H0Y = mem->allocate<float>(count);
		asset->wTerm = mem->allocate<float>(count);
		for (std::size_t i = 0; i < count; i++)
		{
			data.at("complex").at(i).at("real").get_to(asset->H0X[i]);
			data.at("complex").at(i).at("imag").get_to(asset->H0Y[i]);
			data.at("wTerm").at(i).get_to(asset->wTerm[i]);
		}

		asset->image = mem->allocate<image_t>();
		asset->image->name = mem->duplicate_string(image_name);
		asset->stagingImage = mem->allocate<image_t>();
		asset->stagingImage->name = mem->duplicate_string(data.at("stagingImage").get<std::string>());
		return asset;
	}
}
