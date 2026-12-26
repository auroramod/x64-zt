#include <std_include.hpp>
#include "dxil.hpp"
#include "dxil_rebind.hpp"
#include "dxil_text.hpp"

#include <objidl.h>
#include <dxcapi.h>
#include <wrl/client.h>

namespace dxil
{
	namespace
	{
		using Microsoft::WRL::ComPtr;

		struct __declspec(uuid("5F956ED5-78D1-4B15-8247-F7187614A041")) IDxbcConverter : IUnknown
		{
			virtual HRESULT __stdcall Convert(const void* dxbc, UINT32 dxbc_size, const wchar_t* options, void** dxil, UINT32* dxil_size, wchar_t** diagnostics) = 0;
		};

		constexpr GUID clsid_dxbc_converter{0x4900391E, 0xB752, 0x4EDD, {0xA8, 0x85, 0x6F, 0xB7, 0x6E, 0x25, 0xAD, 0xDB}};

		struct text_range
		{
			std::size_t begin;
			std::size_t size;
		};

		struct edit
		{
			text_range range;
			std::string text;
		};

		void check(const HRESULT result, const char* what)
		{
			if (FAILED(result))
			{
				throw std::runtime_error(std::format("dxil: {} failed ({:08X})", what, static_cast<std::uint32_t>(result)));
			}
		}

		std::vector<std::filesystem::path> get_compiler_paths()
		{
			std::vector<std::filesystem::path> paths;
			std::array<wchar_t, 0x1000> buffer{};
			GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
			paths.emplace_back(std::filesystem::path(buffer.data()).parent_path() / "dxcompiler.dll");

			if (GetEnvironmentVariableW(L"ProgramFiles(x86)", buffer.data(), static_cast<DWORD>(buffer.size())))
			{
				std::error_code error;
				std::vector<std::filesystem::path> kits;
				for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(buffer.data()) / "Windows Kits/10/bin", error))
				{
					kits.emplace_back(entry.path() / "x64/dxcompiler.dll");
				}

				std::ranges::sort(kits, std::greater{});
				paths.insert(paths.end(), kits.begin(), kits.end());
			}

			return paths;
		}

		DxcCreateInstanceProc get_create_instance(const HMODULE library, const char* name)
		{
			const auto create_instance = library ? reinterpret_cast<DxcCreateInstanceProc>(GetProcAddress(library, "DxcCreateInstance")) : nullptr;
			if (!create_instance)
			{
				throw std::runtime_error(std::format("dxil: cannot load {}. Copy it next to zonetool.exe", name));
			}

			return create_instance;
		}

		DxcCreateInstanceProc get_compiler()
		{
			return get_create_instance(load_compiler(), "dxcompiler.dll");
		}

		DxcCreateInstanceProc get_converter()
		{
			static const auto library = LoadLibraryExW(L"dxilconv.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
			return get_create_instance(library, "dxilconv.dll");
		}

		ComPtr<IDxcBlobEncoding> create_blob(const std::string_view data, const UINT32 code_page)
		{
			ComPtr<IDxcLibrary> library;
			check(get_compiler()(CLSID_DxcLibrary, IID_PPV_ARGS(&library)), "DxcLibrary");

			ComPtr<IDxcBlobEncoding> blob;
			check(library->CreateBlobWithEncodingOnHeapCopy(data.data(), static_cast<UINT32>(data.size()), code_page, &blob), "blob creation");
			return blob;
		}

		std::string to_string(IDxcBlob* blob)
		{
			return std::string(static_cast<const char*>(blob->GetBufferPointer()), blob->GetBufferSize());
		}

		std::int32_t parse_integer(const std::string_view text)
		{
			std::int32_t value{};
			const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
			if (result.ec != std::errc{} || result.ptr != text.data() + text.size())
			{
				throw std::runtime_error(std::format("dxil: \"{}\" is not an integer", text));
			}

			return value;
		}

		std::vector<std::string_view> split_operands(const std::string_view list)
		{
			std::vector<std::string_view> operands;
			auto depth = 0;
			auto quoted = false;
			std::size_t begin = 0;
			for (std::size_t i = 0; i <= list.size(); i++)
			{
				const auto character = i < list.size() ? list[i] : ',';
				quoted ^= character == '"';
				depth += !quoted && (character == '{' || character == '[' || character == '(');
				depth -= !quoted && (character == '}' || character == ']' || character == ')');
				if (i < list.size() && (character != ',' || depth || quoted))
				{
					continue;
				}

				const auto operand = list.substr(begin, i - begin);
				const auto first = operand.find_first_not_of(' ');
				operands.emplace_back(first == std::string_view::npos ? std::string_view{} : operand.substr(first));
				begin = i + 1;
			}

			return operands;
		}

		std::unordered_map<std::string_view, std::string_view> read_metadata(const std::string_view text)
		{
			std::unordered_map<std::string_view, std::string_view> nodes;
			for (std::size_t begin = 0; begin < text.size();)
			{
				const auto end = std::min(text.find('\n', begin), text.size());
				const auto line = text.substr(begin, end - begin);
				begin = end + 1;

				const auto assign = line.find(" = ");
				const auto open = line.find("!{", assign == std::string_view::npos ? line.size() : assign);
				const auto close = line.rfind('}');
				if (line.starts_with('!') && open != std::string_view::npos && close != std::string_view::npos && close >= open + 2)
				{
					nodes.emplace(line.substr(0, assign), line.substr(open + 2, close - open - 2));
				}
			}

			return nodes;
		}

		edit replace(const std::string_view text, const std::string_view part, std::string value)
		{
			return {{static_cast<std::size_t>(part.data() - text.data()), part.size()}, std::move(value)};
		}

		std::string integer_operand(const std::int32_t value)
		{
			return std::format("i32 {}", value);
		}

		std::int32_t read_integer_operand(const std::string_view operand)
		{
			if (!operand.starts_with("i32 "))
			{
				throw std::runtime_error(std::format("dxil: \"{}\" is not an i32 operand", operand));
			}

			return parse_integer(operand.substr(4));
		}

		resource_binding read_binding(const resource_class type, const std::vector<std::string_view>& operands)
		{
			resource_binding binding{};
			binding.type = type;
			binding.space = read_integer_operand(operands.at(3));
			binding.lower_bound = read_integer_operand(operands.at(4));
			binding.count = read_integer_operand(operands.at(5));
			binding.kind = type == resource_class_srv || type == resource_class_uav ? read_integer_operand(operands.at(6)) : 0;
			return binding;
		}

		std::string assemble_blob(IDxcBlob* source)
		{
			ComPtr<IDxcAssembler> assembler;
			check(get_compiler()(CLSID_DxcAssembler, IID_PPV_ARGS(&assembler)), "DxcAssembler");

			ComPtr<IDxcOperationResult> operation;
			check(assembler->AssembleToContainer(source, &operation), "assembly");

			HRESULT status{};
			check(operation->GetStatus(&status), "assembly status");
			if (FAILED(status))
			{
				ComPtr<IDxcBlobEncoding> errors;
				operation->GetErrorBuffer(&errors);
				throw std::runtime_error("dxil: assembly failed: " + (errors ? to_string(errors.Get()) : std::string{}));
			}

			ComPtr<IDxcBlob> container;
			check(operation->GetResult(&container), "assembly result");

			auto result = to_string(container.Get());
			sign_container(result);
			return result;
		}
	}

	HMODULE load_compiler(const std::filesystem::path& game_folder)
	{
		static const auto library = [&]() -> HMODULE
		{
			auto paths = get_compiler_paths();
			paths.emplace_back(game_folder / "dxcompiler.dll");
			for (const auto& path : paths)
			{
				std::error_code error;
				const auto validator = path.parent_path() / "dxil.dll";
				if (!path.is_absolute() || !std::filesystem::exists(path, error) || !std::filesystem::exists(validator, error))
				{
					continue;
				}

				LoadLibraryExW(validator.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
				if (const auto module = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH))
				{
					return module;
				}
			}

			return nullptr;
		}();

		return library;
	}

	std::string lift_dxbc(const std::string_view container)
	{
		ComPtr<IDxbcConverter> converter;
		check(get_converter()(clsid_dxbc_converter, IID_PPV_ARGS(&converter)), "DxbcConverter");

		void* data{};
		UINT32 size{};
		wchar_t* diagnostics{};
		const auto result = converter->Convert(container.data(), static_cast<UINT32>(container.size()), L"", &data, &size, &diagnostics);
		const auto free_memory = gsl::finally([&]
		{
			CoTaskMemFree(data);
			CoTaskMemFree(diagnostics);
		});

		check(result, "DXBC conversion");
		return std::string(static_cast<const char*>(data), size);
	}

	std::string disassemble(const std::string_view container)
	{
		ComPtr<IDxcCompiler> compiler;
		check(get_compiler()(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler)), "DxcCompiler");

		ComPtr<IDxcBlobEncoding> text;
		check(compiler->Disassemble(create_blob(container, 0).Get(), &text), "disassembly");

		auto result = to_string(text.Get());
		std::erase(result, '\0');
		std::erase(result, '\r');
		return result;
	}

	std::string assemble(const std::string_view text)
	{
		return assemble_blob(create_blob(text, CP_UTF8).Get());
	}

	std::string compile_pixel_shader(const std::string& source)
	{
		ComPtr<IDxcCompiler3> compiler;
		check(get_compiler()(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler)), "DxcCompiler3");

		const DxcBuffer buffer{source.data(), source.size(), DXC_CP_UTF8};
		std::array<const wchar_t*, 5> arguments{L"-E", L"ps_main", L"-T", L"ps_6_1", L"-O3"};
		ComPtr<IDxcResult> operation;
		check(compiler->Compile(&buffer, arguments.data(), static_cast<UINT32>(arguments.size()), nullptr, IID_PPV_ARGS(&operation)), "compilation");

		HRESULT status{};
		check(operation->GetStatus(&status), "compilation status");
		if (FAILED(status))
		{
			ComPtr<IDxcBlobEncoding> errors;
			operation->GetErrorBuffer(&errors);
			throw std::runtime_error("dxil: compilation failed: " + (errors ? to_string(errors.Get()) : std::string{}));
		}

		ComPtr<IDxcBlob> container;
		check(operation->GetResult(&container), "compilation result");
		return to_string(container.Get());
	}

	std::vector<std::pair<resource_binding, std::int32_t>> read_bindings(const std::string_view text)
	{
		std::vector<std::pair<resource_binding, std::int32_t>> bindings;
		const auto metadata = read_metadata(text);
		const auto resources = metadata.find("!dx.resources");
		if (resources == metadata.end())
		{
			return bindings;
		}

		const auto lists = split_operands(metadata.at(resources->second));
		for (auto type = 0; type < static_cast<std::int32_t>(lists.size()); type++)
		{
			if (lists[type] == "null")
			{
				continue;
			}

			for (const auto node : split_operands(metadata.at(lists[type])))
			{
				const auto operands = split_operands(metadata.at(node));
				bindings.emplace_back(read_binding(static_cast<resource_class>(type), operands), read_integer_operand(operands.at(0)));
			}
		}

		return bindings;
	}

	std::string optimize(const std::string_view text)
	{
		const auto container = assemble(text);
		const auto bitcode = find_bitcode(reinterpret_cast<const std::uint8_t*>(container.data()), container.size(), false);
		if (!bitcode)
		{
			throw std::runtime_error("dxil: the module has no bitcode");
		}

		ComPtr<IDxcOptimizer> optimizer;
		check(get_compiler()(CLSID_DxcOptimizer, IID_PPV_ARGS(&optimizer)), "DxcOptimizer");

		ComPtr<IDxcBlob> module;
		ComPtr<IDxcBlobEncoding> output;
		std::array<const wchar_t*, 4> passes{L"-globaldce", L"-adce", L"-simplifycfg", L"-adce"};
		const std::string_view data(reinterpret_cast<const char*>(bitcode->data()), bitcode->size());
		check(optimizer->RunOptimizer(create_blob(data, 0).Get(), passes.data(), static_cast<UINT32>(passes.size()), &module, &output), "optimization");
		return assemble_blob(module.Get());
	}

	std::string rebind_text(const std::string_view text, const rebind_function& rebind)
	{
		const auto metadata = read_metadata(text);
		const auto resources = metadata.find("!dx.resources");
		if (resources == metadata.end())
		{
			return std::string(text);
		}

		std::vector<edit> edits;
		std::map<std::pair<std::int32_t, std::int32_t>, std::int32_t> offsets;
		const auto lists = split_operands(metadata.at(resources->second));
		for (auto type = 0; type < static_cast<std::int32_t>(lists.size()); type++)
		{
			if (lists[type] == "null")
			{
				continue;
			}

			for (const auto node : split_operands(metadata.at(lists[type])))
			{
				const auto operands = split_operands(metadata.at(node));
				const auto binding = read_binding(static_cast<resource_class>(type), operands);

				const auto slot = rebind(binding);
				edits.emplace_back(replace(text, operands[3], integer_operand(slot.space)));
				edits.emplace_back(replace(text, operands[4], integer_operand(slot.lower_bound)));
				offsets[{type, read_integer_operand(operands.at(0))}] = slot.lower_bound - binding.lower_bound;
			}
		}

		constexpr std::string_view create_handle = "@dx.op.createHandle(";
		auto index_count = 0;
		for (auto call = text.find(create_handle); call != std::string_view::npos; call = text.find(create_handle, call + 1))
		{
			const auto line = text.rfind('\n', call) + 1;
			if (text.substr(line).starts_with("declare"))
			{
				continue;
			}

			const auto arguments = call + create_handle.size();
			const auto operands = split_operands(text.substr(arguments, text.find(')', arguments) - arguments));
			const auto type = parse_integer(operands.at(1).substr(operands[1].find(' ') + 1));
			const auto offset = offsets.at({type, read_integer_operand(operands.at(2))});
			if (!offset)
			{
				continue;
			}

			const auto index = operands.at(3).substr(4);
			if (index.starts_with('%'))
			{
				const auto name = std::format("%rebind.{}", index_count++);
				edits.push_back({{line, 0}, std::format("  {} = add i32 {}, {}\n", name, index, offset)});
				edits.emplace_back(replace(text, index, name));
			}
			else
			{
				edits.emplace_back(replace(text, index, std::to_string(parse_integer(index) + offset)));
			}
		}

		std::ranges::sort(edits, {}, [](const edit& entry)
		{
			return entry.range.begin;
		});

		std::string result;
		std::size_t position = 0;
		for (const auto& entry : edits)
		{
			result.append(text.substr(position, entry.range.begin - position));
			result.append(entry.text);
			position = entry.range.begin + entry.range.size;
		}

		result.append(text.substr(position));
		return result;
	}

	std::string rebind(const std::string_view container, const rebind_function& rebind)
	{
		return assemble(rebind_text(disassemble(container), rebind));
	}
}
