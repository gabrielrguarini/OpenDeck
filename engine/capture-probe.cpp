// Run in a fresh output directory. Sample the exact slideshow HWND for 20 s.
#include <windows.h>
#include <d3d11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#ifdef PRESENTATION_SPOUT
#include <dxgi1_6.h>
#include "SpoutDX.h"
#endif

using namespace winrt;
using namespace winrt::Windows::Graphics::Capture;
using namespace winrt::Windows::Graphics::DirectX;

int wmain(int argc, wchar_t** argv) try {
    if (argc != 2) return 2;
    init_apartment();
    HWND hwnd = reinterpret_cast<HWND>(std::stoull(argv[1]));
    if (!IsWindow(hwnd) || !GraphicsCaptureSession::IsSupported()) return 3;
    auto factory = get_activation_factory<GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
    GraphicsCaptureItem item{nullptr};
    check_hresult(factory->CreateForWindow(hwnd, guid_of<GraphicsCaptureItem>(), put_abi(item)));
    com_ptr<ID3D11Device> device;
    com_ptr<ID3D11DeviceContext> context;
    com_ptr<IDXGIAdapter1> adapter;
#ifdef PRESENTATION_SPOUT
    com_ptr<IDXGIFactory6> adapters;
    check_hresult(CreateDXGIFactory1(IID_PPV_ARGS(adapters.put())));
    check_hresult(adapters->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
        IID_PPV_ARGS(adapter.put())));
    DXGI_ADAPTER_DESC1 selected{};
    check_hresult(adapter->GetDesc1(&selected));
    std::wcerr << L"Spout GPU: " << selected.Description << std::endl;
#endif
    check_hresult(D3D11CreateDevice(adapter.get(), adapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
        device.put(), nullptr, context.put()));
    com_ptr<::IInspectable> wrapper;
    check_hresult(CreateDirect3D11DeviceFromDXGIDevice(device.as<IDXGIDevice>().get(), wrapper.put()));
    auto pool = Direct3D11CaptureFramePool::CreateFreeThreaded(
        wrapper.as<Direct3D11::IDirect3DDevice>(), DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, item.Size());
    auto session = pool.CreateCaptureSession(item);
    session.StartCapture();
#ifdef PRESENTATION_SPOUT
    spoutDX sender;
    if (!sender.OpenDirectX11(device.get()) || !sender.SetSenderName("Presentation Source Test")) return 6;
#endif
    using clock = std::chrono::steady_clock;
    auto start = clock::now();
    unsigned samples = 0;
    std::cout << "sample,elapsed_ms,foreground_hwnd\n";
#ifdef PRESENTATION_SPOUT
    // The PowerPoint script owns the slideshow window and closes it after the test.
    while (IsWindow(hwnd)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
#else
    while (clock::now() - start < std::chrono::seconds(20)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
#endif
        auto frame = pool.TryGetNextFrame();
        if (!frame) continue;
        auto access = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        com_ptr<ID3D11Texture2D> texture;
        check_hresult(access->GetInterface(IID_PPV_ARGS(texture.put())));
#ifdef PRESENTATION_SPOUT
        if (!sender.SendTexture(texture.get())) return 7;
        ++samples;
        if (samples == 1) std::cout << "Spout sender ready" << std::endl;
#else
        D3D11_TEXTURE2D_DESC desc{};
        texture->GetDesc(&desc);
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.BindFlags = desc.MiscFlags = 0;
        com_ptr<ID3D11Texture2D> staging;
        check_hresult(device->CreateTexture2D(&desc, nullptr, staging.put()));
        context->CopyResource(staging.get(), texture.get());
        D3D11_MAPPED_SUBRESOURCE pixels{};
        check_hresult(context->Map(staging.get(), 0, D3D11_MAP_READ, 0, &pixels));
        // Downsample for review. PPM keeps this diagnostic independent of image codecs.
        std::ofstream out("frame-" + std::to_string(samples) + ".ppm", std::ios::binary);
        out << "P6\n" << (desc.Width+7)/8 << " " << (desc.Height+7)/8 << "\n255\n";
        for (UINT y = 0; y < desc.Height; y += 8) {
            auto row = static_cast<unsigned char*>(pixels.pData) + y * pixels.RowPitch;
            for (UINT x = 0; x < desc.Width; x += 8) {
                auto p = row + x * 4;
                out.put(p[2]).put(p[1]).put(p[0]);
            }
        }
        context->Unmap(staging.get(), 0);
        out.close();
        if (!out) return 4;
        std::cout << samples++ << "," << std::chrono::duration_cast<std::chrono::milliseconds>(
            clock::now()-start).count() << "," << GetForegroundWindow() << std::endl;
#endif
    }
    return samples ? 0 : 5;
} catch (const hresult_error& e) {
    std::wcerr << e.message().c_str() << std::endl;
    return 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
    return 1;
}
