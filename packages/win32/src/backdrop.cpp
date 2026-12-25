#include "backdrop.hpp"

#include "graphics.hpp"

#include <d2d1effects.h>
#include <windows.graphics.effects.interop.h>

#include <cstdint>

namespace composi::ui {
namespace {

namespace effects = winrt::Windows::Graphics::Effects;
namespace abi = ABI::Windows::Graphics::Effects;

constexpr float kBlur = 30; // the standard deviation in pixels

/// The blur of Direct2D as an effect for a visual. The Windows SDK has no class for it.
struct Blur : winrt::implements<Blur, effects::IGraphicsEffect, effects::IGraphicsEffectSource, abi::IGraphicsEffectD2D1Interop> {
    winrt::hstring name = L"Blur";
    effects::IGraphicsEffectSource source = wuc::CompositionEffectSourceParameter(L"source");

    winrt::hstring Name() const {
        return name;
    }
    void Name(winrt::hstring const &value) {
        name = value;
    }

    HRESULT STDMETHODCALLTYPE GetEffectId(GUID *id) noexcept override {
        *id = CLSID_D2D1GaussianBlur;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetNamedPropertyMapping(LPCWSTR,
                                                      UINT *,
                                                      abi::GRAPHICS_EFFECT_PROPERTY_MAPPING *) noexcept override {
        return E_INVALIDARG;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyCount(UINT *count) noexcept override {
        *count = 3;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetProperty(UINT index,
                                          ABI::Windows::Foundation::IPropertyValue **value) noexcept override {
        try {
            using winrt::Windows::Foundation::PropertyValue;
            winrt::Windows::Foundation::IInspectable result;
            switch (index) {
            case D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION:
                result = PropertyValue::CreateSingle(kBlur);
                break;
            case D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION:
                result = PropertyValue::CreateUInt32(D2D1_GAUSSIANBLUR_OPTIMIZATION_BALANCED);
                break;
            case D2D1_GAUSSIANBLUR_PROP_BORDER_MODE:
                result = PropertyValue::CreateUInt32(D2D1_BORDER_MODE_HARD);
                break;
            default:
                return E_BOUNDS;
            }
            result.as(
               winrt::guid_of<winrt::Windows::Foundation::IPropertyValue>(),
               reinterpret_cast<void **>(value));
            return S_OK;
        } catch (...) {
            return winrt::to_hresult();
        }
    }
    HRESULT STDMETHODCALLTYPE GetSource(UINT,
                                        abi::IGraphicsEffectSource **value) noexcept override {
        winrt::copy_to_abi(source, *reinterpret_cast<void **>(value));
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetSourceCount(UINT *count) noexcept override {
        *count = 1;
        return S_OK;
    }
};

} // namespace

wuc::CompositionBrush make_backdrop(Blend blend,
                                    bool in_popup) {
    if (!transparency_is_on()) {
        return nullptr;
    }
    wuc::Compositor const &compositor = Graphics::get().compositor();
    if (blend == Blend::BehindWindow) {
        auto const wallpaper = compositor.try_as<wuc::ICompositorWithBlurredWallpaperBackdropBrush>(); // Windows 11
        return wallpaper != nullptr ? wallpaper.TryCreateBlurredWallpaperBackdropBrush() : nullptr;
    }
    if (in_popup) {
        return compositor.CreateHostBackdropBrush();
    }
    static auto const &factory = forever(compositor.CreateEffectFactory(winrt::make<Blur>()));
    wuc::CompositionEffectBrush const brush = factory.CreateBrush();
    brush.SetSourceParameter(L"source", compositor.CreateBackdropBrush());
    return brush;
}

Color backdrop_tint(Material const &material,
                    bool has_backdrop) {
    bool const dark = material.appearance ? *material.appearance == Appearance::Dark : system_is_dark();
    Color color = dark ? Color{0.125, 0.125, 0.125} : Color{0.953, 0.953, 0.953};
    double alpha = 0.7;
    switch (material.kind) {
    case MaterialKind::Window:
    case MaterialKind::Sidebar:
        break;
    case MaterialKind::TitleBar:
    case MaterialKind::Header:
        alpha = 0.75;
        break;
    case MaterialKind::Menu:
    case MaterialKind::Popover:
    case MaterialKind::Sheet:
        color = dark ? Color{0.17, 0.17, 0.17} : Color{0.988, 0.988, 0.988};
        alpha = 0.85; // a text must stay easy to read on any content
        break;
    case MaterialKind::Hud:
        color = dark ? Color{0.1, 0.1, 0.1} : Color{0.95, 0.95, 0.95};
        alpha = 0.6;
        break;
    }
    color.alpha = has_backdrop ? alpha : 1;
    return color;
}

} // namespace composi::ui
