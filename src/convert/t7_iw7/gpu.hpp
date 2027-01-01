#pragma once

#include <d3d11.h>
#include <dxgi.h>
#include <mutex>
#include <wrl/client.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace zonetool::t7
{
	namespace converter::iw7
	{
		inline std::mutex gpu_mutex;

		inline Microsoft::WRL::ComPtr<IDXGIAdapter1> pick_best_adapter()
		{
			Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
			if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf()))))
			{
				return nullptr;
			}
			Microsoft::WRL::ComPtr<IDXGIAdapter1> best;
			SIZE_T best_vram = 0;
			for (UINT i = 0; ; i++)
			{
				Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
				if (factory->EnumAdapters1(i, adapter.GetAddressOf()) == DXGI_ERROR_NOT_FOUND)
				{
					break;
				}
				DXGI_ADAPTER_DESC1 desc{};
				if (FAILED(adapter->GetDesc1(&desc)) || (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
				{
					continue;
				}
				if (!best || desc.DedicatedVideoMemory > best_vram)
				{
					best = adapter;
					best_vram = desc.DedicatedVideoMemory;
				}
			}
			return best;
		}

		inline HRESULT create_hardware_device(ID3D11Device** device, ID3D11DeviceContext** context)
		{
			const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0 };
			auto adapter = pick_best_adapter();
			HRESULT hr = E_FAIL;
			if (adapter)
			{
				hr = D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, levels, 1, D3D11_SDK_VERSION,
					device, nullptr, context);
			}
			if (FAILED(hr))
			{
				hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 1, D3D11_SDK_VERSION,
					device, nullptr, context);
			}
			if (SUCCEEDED(hr) && device && *device)
			{
				Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;
				if (SUCCEEDED((*device)->QueryInterface(IID_PPV_ARGS(dxgi.GetAddressOf()))))
				{
					dxgi->SetGPUThreadPriority(-7);
				}
			}
			return hr;
		}

		inline ID3D11Device* gpu_device()
		{
			static std::once_flag once;
			static Microsoft::WRL::ComPtr<ID3D11Device> device;
			std::call_once(once, []
			{
				if (FAILED(create_hardware_device(device.GetAddressOf(), nullptr)))
				{
					device.Reset();
					ZONETOOL_INFO("no Direct3D 11 device: BC6H and BC7 are encoded on the CPU");
				}
				else
				{
					Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;
					Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
					DXGI_ADAPTER_DESC desc{};
					if (SUCCEEDED(device.As(&dxgi)) && SUCCEEDED(dxgi->GetAdapter(adapter.GetAddressOf()))
						&& SUCCEEDED(adapter->GetDesc(&desc)))
					{
						ZONETOOL_INFO("Direct3D 11 GPU: %ls (%llu MB VRAM)", desc.Description,
							static_cast<unsigned long long>(desc.DedicatedVideoMemory >> 20));
					}
				}
			});
			return device.Get();
		}
	}
}
