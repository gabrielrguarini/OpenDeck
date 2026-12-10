// Run in a fresh output directory. Sample the exact slideshow HWND for 20 s.
#include <windows.h>
#include "../include/opendeck-session.h"
#include <d3d11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#ifdef PRESENTATION_SPOUT
#include <dxgi1_6.h>
#include "SpoutDX.h"
#include <winrt/Windows.Data.Pdf.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#endif

using namespace winrt;
using namespace winrt::Windows::Graphics::Capture;
using namespace winrt::Windows::Graphics::DirectX;

int wmain(int argc, wchar_t** argv) try {
    if (argc < 2) return 2;
    init_apartment();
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
#ifdef PRESENTATION_SPOUT
    const bool pdf = wcscmp(argv[1], L"--pdf") == 0;
    if (pdf && argc != 4) return 2;
    std::string name = argc >= 3 ? to_string(hstring(argv[2])) : "Presentation Source Test";
    handle sessionStop;
    if (argc>=3) {
        sessionStop.attach(OpenEventW(SYNCHRONIZE,FALSE,(std::wstring(argv[2])+L"-stop").c_str()));
        if (!sessionStop) return 8;
    }
    spoutDX sender;
    if (!sender.OpenDirectX11(device.get()) || !sender.SetSenderName(name.c_str())) return 6;
    if (pdf) {
        using namespace winrt::Windows;
        handle previous{OpenEventW(SYNCHRONIZE,FALSE,(std::wstring(argv[2])+L"-prev").c_str())};
        handle next{OpenEventW(SYNCHRONIZE,FALSE,(std::wstring(argv[2])+L"-next").c_str())};
        handle stop{OpenEventW(SYNCHRONIZE,FALSE,(std::wstring(argv[2])+L"-stop").c_str())};
        handle go{OpenEventW(SYNCHRONIZE,FALSE,(std::wstring(argv[2])+L"-go").c_str())};
        handle map{OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,(std::wstring(argv[2])+L"-page").c_str())};
        HANDLE events[]{stop.get(),previous.get(),next.get(),go.get()};
        auto state=static_cast<OpenDeckSessionState*>(MapViewOfFile(map.get(),FILE_MAP_ALL_ACCESS,0,0,sizeof(OpenDeckSessionState)));
        if (!state) return 8;
        auto file = Storage::StorageFile::GetFileFromPathAsync(argv[3]).get();
        auto doc = Data::Pdf::PdfDocument::LoadFromFileAsync(file).get();
        unsigned index = 0;
        InterlockedExchange(&state->currentPage,1);
        InterlockedExchange(&state->pageCount,static_cast<LONG>(doc.PageCount()));
        bool needsRender=true;
        const auto setScroll=[&](float value) {
            value=(std::max)(0.0f,(std::min)(1.0f,value));
            InterlockedExchange(&state->scrollMicros,static_cast<LONG>(value*1000000.0f+0.5f));
        };
        for (;;) {
            auto page = doc.GetPage(index);
            auto size = page.Size();
            auto scale = (std::min)(1920.f/size.Width,1080.f/size.Height);
            const auto renderWidth=(std::max)(1u,unsigned(size.Width*scale));
            const auto renderHeight=(std::max)(1u,unsigned(size.Height*scale));
            if (needsRender) {
                Data::Pdf::PdfPageRenderOptions options;
                options.DestinationWidth(renderWidth);
                options.DestinationHeight(renderHeight);
                Storage::Streams::InMemoryRandomAccessStream stream;
                page.RenderToStreamAsync(stream,options).get();
                stream.Seek(0);
                auto decoder = Graphics::Imaging::BitmapDecoder::CreateAsync(stream).get();
                auto pixels = decoder.GetPixelDataAsync(Graphics::Imaging::BitmapPixelFormat::Bgra8,
                    Graphics::Imaging::BitmapAlphaMode::Straight,Graphics::Imaging::BitmapTransform{},
                    Graphics::Imaging::ExifOrientationMode::IgnoreExifOrientation,
                    Graphics::Imaging::ColorManagementMode::DoNotColorManage).get().DetachPixelData();
                D3D11_TEXTURE2D_DESC desc{};
                desc.Width=decoder.PixelWidth(); desc.Height=decoder.PixelHeight();
                desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
                desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
                D3D11_SUBRESOURCE_DATA data{pixels.data(),desc.Width*4,0};
                com_ptr<ID3D11Texture2D> texture;
                check_hresult(device->CreateTexture2D(&desc,&data,texture.put()));
                if (!sender.SendTexture(texture.get())) return 7;
                needsRender=false;
            }
            auto event=WaitForMultipleObjects(4,events,FALSE,INFINITE);
            if (event==WAIT_OBJECT_0) return 0;
            if (event==WAIT_OBJECT_0+1 || event==WAIT_OBJECT_0+2) {
                const auto outputWidth=(std::max)(1L,InterlockedCompareExchange(&state->outputWidth,0,0));
                const auto outputHeight=(std::max)(1L,InterlockedCompareExchange(&state->outputHeight,0,0));
                const auto mode=InterlockedCompareExchange(&state->sizeMode,0,0);
                const auto zoom=(std::max)(1.0f,(std::min)(4.0f,float(InterlockedCompareExchange(&state->zoomPermille,1000,0))/1000.0f));
                const float ratio=(float(outputWidth)/float(outputHeight))*size.Height/size.Width;
                float extentY{};
                if (mode==0) extentY=float(renderHeight)/float(outputHeight);
                else if (mode==1) extentY=(std::min)(1.0f,ratio);
                else extentY=(std::max)(1.0f,ratio);
                extentY*=zoom;
                const float scrollRange=(std::max)(0.0f,1.0f-1.0f/extentY);
                const float scrollStep=0.8f/extentY;
                float scroll=float(InterlockedCompareExchange(&state->scrollMicros,0,0))/1000000.0f;
                scroll=(std::min)(scroll,scrollRange);
                setScroll(scroll);
                if (event==WAIT_OBJECT_0+1 && scroll>0.0005f) {
                    setScroll((std::max)(0.0f,scroll-scrollStep));
                    needsRender=false;
                } else if (event==WAIT_OBJECT_0+2 && scroll+0.0005f<scrollRange) {
                    setScroll((std::min)(scrollRange,scroll+scrollStep));
                    needsRender=false;
                } else if (event==WAIT_OBJECT_0+1 && index>0) {
                    --index;
                    if (mode==2) {
                        const auto previousPage=doc.GetPage(index);
                        const auto previousSize=previousPage.Size();
                        const float previousRatio=(float(outputWidth)/float(outputHeight))*previousSize.Height/previousSize.Width;
                        const float previousExtentY=(std::max)(1.0f,previousRatio)*zoom;
                        setScroll((std::max)(0.0f,1.0f-1.0f/previousExtentY));
                    } else {
                        setScroll(0.0f);
                    }
                    InterlockedExchange(&state->currentPage,static_cast<LONG>(index+1));
                    needsRender=true;
                } else if (event==WAIT_OBJECT_0+2 && index+1<doc.PageCount()) {
                    ++index;
                    setScroll(0.0f);
                    InterlockedExchange(&state->currentPage,static_cast<LONG>(index+1));
                    needsRender=true;
                }
            }
            if (event==WAIT_OBJECT_0+3) {
                const auto target=InterlockedExchange(&state->requestedPage,0);
                if (target>0 && unsigned(target)<=doc.PageCount()) {
                    index=unsigned(target)-1;
                    setScroll(0.0f);
                    InterlockedExchange(&state->currentPage,target);
                    needsRender=true;
                }
            }
            if (event==WAIT_FAILED) return 8;
        }
    }
#endif
    HWND hwnd = reinterpret_cast<HWND>(std::stoull(argv[1]));
    if (!IsWindow(hwnd) || !GraphicsCaptureSession::IsSupported()) return 3;
    auto factory = get_activation_factory<GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
    GraphicsCaptureItem item{nullptr};
    check_hresult(factory->CreateForWindow(hwnd, guid_of<GraphicsCaptureItem>(), put_abi(item)));
    com_ptr<::IInspectable> wrapper;
    check_hresult(CreateDirect3D11DeviceFromDXGIDevice(device.as<IDXGIDevice>().get(), wrapper.put()));
    auto pool = Direct3D11CaptureFramePool::CreateFreeThreaded(
        wrapper.as<Direct3D11::IDirect3DDevice>(), DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, item.Size());
    auto session = pool.CreateCaptureSession(item);
    session.IsCursorCaptureEnabled(false);
    session.StartCapture();
    using clock = std::chrono::steady_clock;
    auto start = clock::now();
    unsigned samples = 0;
    std::cout << "sample,elapsed_ms,foreground_hwnd\n";
#ifdef PRESENTATION_SPOUT
    // The PowerPoint script owns the slideshow window and closes it after the test.
    while (IsWindow(hwnd) && (!sessionStop || WaitForSingleObject(sessionStop.get(),0)==WAIT_TIMEOUT)) {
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
