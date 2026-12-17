#include <std_include.hpp>
#include "localize.hpp"
#include "../zone/loader.hpp"

#include <mutex>
#include <xsk/gsc/engine/iw8.hpp>

namespace zonetool::iw8
{
	namespace
	{
		const xsk::gsc::iw8::context& get_iw8_decrypt_context()
		{
			static std::once_flag once;
			static xsk::gsc::iw8::context ctx(xsk::gsc::instance::server);
			std::call_once(once, []()
			{
				ctx.init(xsk::gsc::build::prod, {});
			});
			return ctx;
		}
	}

	using localize_base = zonetool::localize<LocalizeEntry, ASSET_TYPE_LOCALIZE_ENTRY, XAssetType, XAssetHeader, XAssetEntry, XFileBlock>;

	bool localize::parse_localizedstrings_json(zone_base* zone, const std::string& file_name)
	{
		return localize_base::parse_localizedstrings_json(zone, file_name);
	}

	bool localize::parse_localizedstrings_file(zone_base* zone, const std::string& file_name)
	{
		return localize_base::parse_localizedstrings_file(zone, file_name);
	}

	LocalizeEntry* localize::parse(const std::string& name, zone_memory* mem)
	{
		const auto path = "localizedstrings\\"s + name;
		auto file = filesystem::file(path);
		file.open("rb");

		if (file.get_fp())
		{
			ZONETOOL_INFO("Parsing localizedstring \"%s\"...", name.data());

			auto* localized = mem->allocate<LocalizeEntry>();
			localized->name = mem->duplicate_string(name);

			const auto size = file.size();
			auto data = file.read_bytes(size);
			localized->value = mem->duplicate_string(std::string(data.begin(), data.end()));

			file.close();
			return localized;
		}

		return nullptr;
	}

	void localize::init(void* asset, zone_memory* mem)
	{
		if (asset)
		{
			auto* m_asset = reinterpret_cast<LocalizeEntry*>(asset);
			this->asset_ = mem->allocate<LocalizeEntry>();
			this->asset_->name = mem->duplicate_string(m_asset->name);
			this->asset_->value = mem->duplicate_string(m_asset->value);
		}
		else
		{
			this->asset_ = db_find_x_asset_header_safe<XAssetHeader, XAssetType>(this->type(), this->name().data()).localize;
			if (!this->asset_)
			{
				return;
			}
		}
		this->name_ = this->asset_->name;
	}

	void localize::init(const std::string& name, zone_memory* mem)
	{
		this->name_ = name;

		if (this->referenced())
		{
			this->asset_ = mem->allocate<LocalizeEntry>();
			this->asset_->name = mem->duplicate_string(name);
			return;
		}

		this->asset_ = parse(name, mem);
		if (!this->asset_)
		{
			this->asset_ = db_find_x_asset_header_safe<XAssetHeader, XAssetType>(this->type(), this->name_.data()).localize;
		}
	}

	void localize::prepare(zone_buffer* buf, zone_memory* mem)
	{
	}

	void localize::load_depending(zone_base* zone)
	{
	}

	std::string localize::name()
	{
		return this->name_;
	}

	std::int32_t localize::type()
	{
		return ASSET_TYPE_LOCALIZE_ENTRY;
	}

	void localize::read(zone_reader& reader, LocalizeEntry* asset)
	{
		reader.push_stream(XFILE_BLOCK_VIRTUAL);
		reader.read_string(asset->name);
		reader.read_string(asset->value);
		reader.pop_stream();

		if (is_loading_164() && asset->value)
		{
			const std::string raw(asset->value);
			const auto decrypted = get_iw8_decrypt_context().decrypt_string(raw);
			if (decrypted != raw)
			{
				auto* out = reader.allocate<char>(decrypted.size() + 1);
				std::memcpy(out, decrypted.data(), decrypted.size() + 1);
				asset->value = out;
			}
		}
	}

	void localize::write(zone_base* zone, zone_buffer* buf)
	{
		auto* data = this->asset_;
		auto* dest = buf->write<LocalizeEntry>(data);

		buf->push_stream(XFILE_BLOCK_VIRTUAL);
		dest->name = buf->write_str(this->name());
		if (data->value)
		{
			dest->value = buf->write_str(data->value);
		}
		buf->pop_stream();
	}

	void localize::dump(LocalizeEntry* asset)
	{
		if (asset)
		{
			const auto path = "localizedstrings\\"s + asset->name;
			auto file = filesystem::file(path);
			file.open("wb");
			file.write(asset->value, strlen(asset->value), 1);
			file.close();
		}
	}
}
