#include "image.hpp"

#include <d2d1svg.h>
#include <shlwapi.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace composi::ui {
namespace {

std::filesystem::path program_folder() {
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(
       nullptr,
       path.data(),
       static_cast<DWORD>(path.size())));
    return std::filesystem::path(path).parent_path();
}

com_ptr<ID2D1SvgDocument> parse_svg(ID2D1DeviceContext5 &context,
                                    std::string const &source) {
    com_ptr<IStream> stream;
    stream.attach(SHCreateMemStream(
       reinterpret_cast<BYTE const *>(source.data()),
       static_cast<UINT>(source.size())));
    com_ptr<ID2D1SvgDocument> document;
    if (!stream || FAILED(context.CreateSvgDocument(stream.get(), {1, 1}, document.put()))) {
        return nullptr;
    }
    return document;
}

/// The size in the attributes of the root element, or the one of its view box.
Size svg_size(ID2D1SvgDocument &document) {
    com_ptr<ID2D1SvgElement> root;
    document.GetRoot(root.put());
    if (!root) {
        return {};
    }
    Size size;
    auto const length = [&](wchar_t const *name, double &result) {
        D2D1_SVG_LENGTH value{};
        if (root->IsAttributeSpecified(name) && SUCCEEDED(root->GetAttributeValue(name, &value)) && value.units == D2D1_SVG_LENGTH_UNITS_NUMBER) {
            result = value.value;
        }
    };
    length(L"width", size.width);
    length(L"height", size.height);
    D2D1_SVG_VIEWBOX box{};
    if ((size.width <= 0 || size.height <= 0) && root->IsAttributeSpecified(L"viewBox") && SUCCEEDED(root->GetAttributeValue(L"viewBox", D2D1_SVG_ATTRIBUTE_POD_TYPE_VIEWBOX, &box, sizeof box))) {
        size = {box.width, box.height};
    }
    return size;
}

void replace_all(std::string &text,
                 std::string_view from,
                 std::string_view to) {
    for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(
                                                                       from,
                                                                       at + to.size())) {
        text.replace(
           at,
           from.size(),
           to);
    }
}

} // namespace

ImageElement::ImageElement() {
    surface_.stretch(wuc::CompositionStretch::Fill);
}

void ImageElement::set(std::string const &file,
                       Fit fit,
                       std::optional<Color> color) {
    if (fit != fit_ || (color != color_ && !svg_.empty())) {
        drawn_scale_ = 0;
    }
    fit_ = fit;
    color_ = color;
    surface_.stretch(fit == Fit::Cover ? wuc::CompositionStretch::UniformToFill : wuc::CompositionStretch::Fill); // during a motion
    if (file != file_) {
        file_ = file;
        load();
    }
}

void ImageElement::load() {
    natural_ = {};
    svg_.clear();
    photo_ = nullptr;
    bitmap_ = nullptr;
    drawn_scale_ = 0;
    bool const is_source = file_.starts_with("<svg");
    std::filesystem::path const path = is_source ? std::filesystem::path() : program_folder() / wide(file_); // an absolute path replaces the folder
    std::wstring type = path.extension().wstring();
    std::ranges::transform(
       type,
       type.begin(),
       [](wchar_t c) {
           return static_cast<wchar_t>(towlower(c));
       });
    if (is_source || type == L".svg") {
        if (is_source) {
            svg_ = file_;
        } else {
            std::ifstream stream(path, std::ios::binary);
            svg_.assign(std::istreambuf_iterator<char>(stream), {});
        }
        // Only a context can read an SVG, so the size needs a small surface.
        Graphics::get().draw(
           Graphics::get().make_surface(),
           {1, 1},
           [&](ID2D1DeviceContext5 &context) {
               if (auto const document = svg_.empty() ? nullptr : parse_svg(context, svg_)) {
                   natural_ = svg_size(*document);
               }
           });
    } else {
        IWICImagingFactory &wic = Graphics::get().wic();
        com_ptr<IWICBitmapDecoder> decoder;
        com_ptr<IWICBitmapFrameDecode> frame;
        com_ptr<IWICFormatConverter> converter;
        com_ptr<IWICBitmap> bitmap;
        UINT width = 0;
        UINT height = 0;
        if (SUCCEEDED(wic.CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, decoder.put()))
            && SUCCEEDED(decoder->GetFrame(0, frame.put()))
            && SUCCEEDED(wic.CreateFormatConverter(converter.put()))
            && SUCCEEDED(converter->Initialize(frame.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))
            && SUCCEEDED(wic.CreateBitmapFromSource(converter.get(), WICBitmapCacheOnLoad, bitmap.put()))
            && SUCCEEDED(bitmap->GetSize(&width, &height))) {
            photo_ = bitmap;
            natural_ = {static_cast<double>(width), static_cast<double>(height)};
        }
    }
    if (natural_.width <= 0 || natural_.height <= 0) {
        natural_ = {};
        std::fputs(
           std::format("composi: no image at {}\n", narrow(path.wstring())).c_str(),
           stderr);
    }
}

void ImageElement::redraw() {
    drawn_scale_ = 0;
    if (window() != nullptr) {
        placed(nullptr);
    }
}

void ImageElement::paint_svg(ID2D1DeviceContext5 &context,
                             Size size) const {
    // Direct2D has no value for `currentColor`, so the source gets the real color.
    Color const color = color_.value_or(default_text_color());
    WinColor const bytes = native(color);
    std::string source = svg_;
    replace_all(
       source,
       "currentColor",
       std::format(
          "#{:02x}{:02x}{:02x}",
          bytes.R,
          bytes.G,
          bytes.B));
    auto const document = parse_svg(context, source);
    if (!document) {
        return;
    }
    D2D1_SIZE_F const natural{
        static_cast<float>(natural_.width),
        static_cast<float>(natural_.height),
    };
    winrt::check_hresult(document->SetViewportSize(natural));
    D2D1_MATRIX_3X2_F base;
    context.GetTransform(&base);
    auto const factor = D2D1::Matrix3x2F::Scale(
       static_cast<float>(size.width) / natural.width,
       static_cast<float>(size.height) / natural.height);
    context.SetTransform(factor * *D2D1::Matrix3x2F::ReinterpretBaseType(&base));
    context.DrawSvgDocument(document.get());
}

void ImageElement::paint_photo(ID2D1DeviceContext5 &context,
                               Size size) {
    if (!bitmap_ || bitmap_generation_ != Graphics::get().generation()) {
        bitmap_ = nullptr;
        winrt::check_hresult(context.CreateBitmapFromWicBitmap(
           photo_.get(),
           nullptr,
           bitmap_.put()));
        bitmap_generation_ = Graphics::get().generation();
    }
    D2D1_RECT_F source{
        0,
        0,
        static_cast<float>(natural_.width),
        static_cast<float>(natural_.height),
    };
    if (fit_ == Fit::Cover) {
        double const factor = std::max(size.width / natural_.width, size.height / natural_.height);
        auto const x = static_cast<float>((natural_.width - size.width / factor) / 2);
        auto const y = static_cast<float>((natural_.height - size.height / factor) / 2);
        source = {
            x,
            y,
            source.right - x,
            source.bottom - y,
        };
    }
    context.DrawBitmap(
       bitmap_.get(),
       D2D1_RECT_F{
           0,
           0,
           static_cast<float>(size.width),
           static_cast<float>(size.height),
       },
       1,
       D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC,
       source);
}

HICON ImageElement::make_icon(int pixels) {
    if (natural_.width <= 0 || pixels <= 0) {
        return nullptr;
    }
    auto const side = static_cast<UINT>(pixels);
    com_ptr<IWICBitmap> bitmap;
    winrt::check_hresult(Graphics::get().wic().CreateBitmap(
       side,
       side,
       GUID_WICPixelFormat32bppPBGRA,
       WICBitmapCacheOnLoad,
       bitmap.put()));
    com_ptr<ID2D1RenderTarget> target;
    winrt::check_hresult(Graphics::get().d2d().CreateWicBitmapRenderTarget(
       bitmap.get(),
       D2D1::RenderTargetProperties(),
       target.put()));
    auto const context = target.as<ID2D1DeviceContext5>();
    double const factor = std::min(pixels / natural_.width, pixels / natural_.height);
    Size const size{natural_.width * factor, natural_.height * factor};
    context->SetDpi(96, 96);
    context->BeginDraw();
    context->Clear(D2D1::ColorF(0, 0));
    context->SetTransform(D2D1::Matrix3x2F::Translation(
       static_cast<float>((pixels - size.width) / 2),
       static_cast<float>((pixels - size.height) / 2)));
    svg_.empty() ? paint_photo(*context, size) : paint_svg(*context, size);
    winrt::check_hresult(context->EndDraw());
    bitmap_ = nullptr; // it belongs to this target

    // An icon needs colors that are not multiplied with the alpha.
    com_ptr<IWICFormatConverter> converter;
    winrt::check_hresult(Graphics::get().wic().CreateFormatConverter(converter.put()));
    winrt::check_hresult(converter->Initialize(
       bitmap.get(),
       GUID_WICPixelFormat32bppBGRA,
       WICBitmapDitherTypeNone,
       nullptr,
       0,
       WICBitmapPaletteTypeCustom));
    std::vector<BYTE> bytes(static_cast<std::size_t>(side) * side * 4);
    winrt::check_hresult(converter->CopyPixels(
       nullptr,
       side * 4,
       static_cast<UINT>(bytes.size()),
       bytes.data()));
    std::vector<BYTE> const mask(static_cast<std::size_t>((side + 15) / 16 * 2) * side); // Windows uses the alpha, but it needs a mask
    ICONINFO info{};
    info.fIcon = TRUE;
    info.hbmColor = CreateBitmap(
       pixels,
       pixels,
       1,
       32,
       bytes.data());
    info.hbmMask = CreateBitmap(
       pixels,
       pixels,
       1,
       1,
       mask.data());
    HICON const icon = CreateIconIndirect(&info);
    DeleteObject(info.hbmColor);
    DeleteObject(info.hbmMask);
    return icon;
}

void ImageElement::placed(Motion) {
    Size const size{
        std::round(rect().size.width * scale()),
        std::round(rect().size.height * scale()),
    }; // in pixels
    if (natural_.width <= 0 || size.width <= 0 || size.height <= 0 || (drawn_scale_ == scale() && drawn_ == size)) {
        return;
    }
    drawn_scale_ = scale();
    drawn_ = size;
    surface_.draw(
       {static_cast<LONG>(size.width), static_cast<LONG>(size.height)},
       [&](ID2D1DeviceContext5 &context) {
           svg_.empty() ? paint_photo(context, size) : paint_svg(context, size);
       });
    // For the whole image, so that lines that cross stay even.
    surface_.sprite().Opacity(svg_.contains("currentColor") ? static_cast<float>(color_.value_or(default_text_color()).alpha) : 1);
}

Size ImageElement::pick_size(Proposal proposal) {
    Size const natural = natural_;
    if (natural.width <= 0 || natural.height <= 0) {
        return {};
    }
    if (!proposal.width && !proposal.height) {
        return natural;
    }
    // The scale at which the whole image fits.
    double scale = std::min(
       proposal.width.value_or(kInfinity) / natural.width,
       proposal.height.value_or(kInfinity) / natural.height);
    if (fit_ == Fit::ScaleDown) {
        scale = std::min(scale, 1.0);
    }
    Size const whole{natural.width * scale, natural.height * scale};
    if (fit_ == Fit::ScaleDown || fit_ == Fit::Contain) {
        return whole;
    }
    return {proposal.width.value_or(whole.width), proposal.height.value_or(whole.height)};
}

} // namespace composi::ui
