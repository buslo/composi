#include "graphics.hpp"

#include <DispatcherQueue.h>
#include <d3d11.h>
#include <windows.ui.composition.interop.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>

namespace composi::ui {
namespace {

/// Composition works only on a thread with a dispatcher queue.
winrt::Windows::System::DispatcherQueueController make_queue() {
    DispatcherQueueOptions const options{
        sizeof(DispatcherQueueOptions),
        DQTYPE_THREAD_CURRENT,
        DQTAT_COM_NONE,
    };
    winrt::Windows::System::DispatcherQueueController controller{nullptr};
    winrt::check_hresult(CreateDispatcherQueueController(
       options,
       reinterpret_cast<ABI::Windows::System::IDispatcherQueueController **>(winrt::put_abi(controller))));
    return controller;
}

winrt::Windows::UI::ViewManagement::UISettings const &settings() {
    static auto const &all = forever(winrt::Windows::UI::ViewManagement::UISettings());
    return all;
}

bool is_device_lost(HRESULT result) {
    return result == DXGI_ERROR_DEVICE_REMOVED || result == DXGI_ERROR_DEVICE_RESET || result == D2DERR_RECREATE_TARGET;
}

} // namespace

Graphics &Graphics::get() {
    // It is never deleted, because the compositor must not go away after the main function.
    static auto *const graphics = new Graphics();
    return *graphics;
}

Graphics::Graphics() {
    winrt::check_hresult(OleInitialize(nullptr)); // also for drag and drop
    if (winrt::Windows::System::DispatcherQueue::GetForCurrentThread() == nullptr) {
        [[maybe_unused]] static auto const &queue = forever(make_queue());
    }
    compositor_ = wuc::Compositor();
    D2D1_FACTORY_OPTIONS const options{};
    winrt::check_hresult(D2D1CreateFactory(
       D2D1_FACTORY_TYPE_SINGLE_THREADED,
       winrt::guid_of<ID2D1Factory6>(),
       &options,
       d2d_.put_void()));
    winrt::check_hresult(DWriteCreateFactory(
       DWRITE_FACTORY_TYPE_SHARED,
       winrt::guid_of<IDWriteFactory7>(),
       reinterpret_cast<IUnknown **>(dwrite_.put())));
    wic_ = winrt::create_instance<IWICImagingFactory>(CLSID_WICImagingFactory);
    auto const interop = compositor_.as<ABI::Windows::UI::Composition::ICompositorInterop>();
    winrt::check_hresult(interop->CreateGraphicsDevice(
       make_device().get(),
       reinterpret_cast<ABI::Windows::UI::Composition::ICompositionGraphicsDevice **>(winrt::put_abi(device_))));
}

com_ptr<ID2D1Device> Graphics::make_device() const {
    com_ptr<ID3D11Device> d3d;
    HRESULT result = E_FAIL;
    for (D3D_DRIVER_TYPE const type : {D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP}) { // the second one needs no graphics card
        result = D3D11CreateDevice(
           nullptr,
           type,
           nullptr,
           D3D11_CREATE_DEVICE_BGRA_SUPPORT,
           nullptr,
           0,
           D3D11_SDK_VERSION,
           d3d.put(),
           nullptr,
           nullptr);
        if (SUCCEEDED(result)) {
            break;
        }
    }
    winrt::check_hresult(result);
    com_ptr<ID2D1Device5> device;
    winrt::check_hresult(d2d_->CreateDevice(d3d.as<IDXGIDevice>().get(), device.put()));
    return device;
}

wuc::CompositionDrawingSurface Graphics::make_surface() const {
    return device_.CreateDrawingSurface(
       {0, 0},
       winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
       winrt::Windows::Graphics::DirectX::DirectXAlphaMode::Premultiplied);
}

void Graphics::draw(wuc::CompositionDrawingSurface const &surface,
                    SIZE pixels,
                    std::function<void(ID2D1DeviceContext5 &)> const &paint) {
    pixels = {std::max(1L, pixels.cx), std::max(1L, pixels.cy)};
    auto const interop = surface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
    com_ptr<ID2D1DeviceContext> base; // BeginDraw knows no newer type
    POINT offset{};
    HRESULT result = interop->Resize(pixels);
    if (SUCCEEDED(result)) {
        result = interop->BeginDraw(
           nullptr,
           winrt::guid_of<ID2D1DeviceContext>(),
           base.put_void(),
           &offset);
    }
    if (SUCCEEDED(result)) {
        auto const context = base.as<ID2D1DeviceContext5>();
        context->SetDpi(96, 96);
        context->SetTransform(D2D1::Matrix3x2F::Translation(
           static_cast<float>(offset.x),
           static_cast<float>(offset.y)));
        context->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); // the surface is transparent
        context->Clear(D2D1::ColorF(0, 0));
        paint(*context);
        result = interop->EndDraw();
    }
    if (is_device_lost(result)) {
        ++generation_;
        winrt::check_hresult(device_.as<ABI::Windows::UI::Composition::ICompositionGraphicsDeviceInterop>()->SetRenderingDevice(make_device().get()));
        if (lost) {
            lost();
        }
        return;
    }
    winrt::check_hresult(result);
}

bool system_is_dark() {
    WinColor const text = settings().GetColorValue(winrt::Windows::UI::ViewManagement::UIColorType::Foreground);
    return text.R + text.G + text.B > 3 * 128;
}

Color default_text_color() {
    return system_is_dark() ? Color{1, 1, 1} : Color{0, 0, 0, 0.9};
}
Color window_color() {
    return system_is_dark() ? Color{0.125, 0.125, 0.125} : Color{0.953, 0.953, 0.953};
}

bool motion_is_on() {
    BOOL on = TRUE;
    SystemParametersInfoW(
       SPI_GETCLIENTAREAANIMATION,
       0,
       &on,
       0);
    return on != FALSE;
}

bool transparency_is_on() {
    return settings().AdvancedEffectsEnabled();
}

WinColor native(Color const &color) {
    auto const byte = [](double value) {
        return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0, 1.0) * 255));
    };
    return {
        byte(color.alpha),
        byte(color.red),
        byte(color.green),
        byte(color.blue),
    };
}

D2D1_COLOR_F d2d_color(Color const &color) {
    return {
        static_cast<float>(color.red),
        static_cast<float>(color.green),
        static_cast<float>(color.blue),
        static_cast<float>(color.alpha),
    };
}

std::wstring wide(std::string_view text) {
    int const length = MultiByteToWideChar(
       CP_UTF8,
       0,
       text.data(),
       static_cast<int>(text.size()),
       nullptr,
       0);
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(
       CP_UTF8,
       0,
       text.data(),
       static_cast<int>(text.size()),
       result.data(),
       length);
    return result;
}

std::string narrow(std::wstring_view text) {
    int const length = WideCharToMultiByte(
       CP_UTF8,
       0,
       text.data(),
       static_cast<int>(text.size()),
       nullptr,
       0,
       nullptr,
       nullptr);
    std::string result(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(
       CP_UTF8,
       0,
       text.data(),
       static_cast<int>(text.size()),
       result.data(),
       length,
       nullptr,
       nullptr);
    return result;
}

} // namespace composi::ui
