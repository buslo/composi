#include "text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

constexpr float kNoLimit = 1e6F;

com_ptr<IDWriteTextLayout> make_layout(std::wstring_view text,
                                       IDWriteTextFormat *format,
                                       double width) {
    com_ptr<IDWriteTextLayout> layout;
    float const limit = std::clamp(
       static_cast<float>(width),
       1.0F,
       kNoLimit);
    winrt::check_hresult(Graphics::get().dwrite().CreateTextLayout(
       text.data(),
       static_cast<UINT32>(text.size()),
       format,
       limit,
       kNoLimit,
       layout.put()));
    return layout;
}

DWRITE_TEXT_METRICS metrics(IDWriteTextLayout *layout) {
    DWRITE_TEXT_METRICS result{};
    winrt::check_hresult(layout->GetMetrics(&result));
    return result;
}

} // namespace

int native(Weight weight) {
    switch (weight) {
    case Weight::Regular:
        return DWRITE_FONT_WEIGHT_NORMAL;
    case Weight::Medium:
        return DWRITE_FONT_WEIGHT_MEDIUM;
    case Weight::Semibold:
        return DWRITE_FONT_WEIGHT_SEMI_BOLD;
    case Weight::Bold:
        return DWRITE_FONT_WEIGHT_BOLD;
    }
    return DWRITE_FONT_WEIGHT_NORMAL;
}

com_ptr<IDWriteTextFormat3> text_format(TextStyle const &style) {
    // Most texts of an app have one of a few styles.
    static std::vector<std::pair<TextStyle, com_ptr<IDWriteTextFormat3>>> known;
    TextStyle const key{
        style.size,
        style.weight,
        {},
    };
    for (auto const &[other, format] : known) {
        if (other == key) {
            return format;
        }
    }
    IDWriteFactory7 &factory = Graphics::get().dwrite();
    static com_ptr<IDWriteFontCollection2> const fonts = [&] {
        com_ptr<IDWriteFontCollection2> all;
        winrt::check_hresult(factory.GetSystemFontCollection(
           FALSE,
           DWRITE_FONT_FAMILY_MODEL_TYPOGRAPHIC,
           all.put()));
        return all;
    }();
    static wchar_t const *const family = [&] {
        UINT32 index = 0;
        BOOL exists = FALSE;
        winrt::check_hresult(fonts->FindFamilyName(
           L"Segoe UI Variable",
           &index,
           &exists));
        return exists ? L"Segoe UI Variable" : L"Segoe UI"; // Windows 10 has only the second one
    }();
    DWRITE_FONT_AXIS_VALUE const axes[] = {{
        DWRITE_FONT_AXIS_TAG_WEIGHT,
        static_cast<float>(native(style.weight)),
    }};
    com_ptr<IDWriteTextFormat3> format;
    winrt::check_hresult(factory.CreateTextFormat(
       family,
       fonts.get(),
       axes,
       1,
       std::max(1.0F, static_cast<float>(style.size)),
       L"",
       format.put()));
    winrt::check_hresult(format->SetAutomaticFontAxes(DWRITE_AUTOMATIC_FONT_AXES_OPTICAL_SIZE)); // a large text gets finer letters
    if (known.size() == 64) {
        known.erase(known.begin()); // an animated size makes many
    }
    known.emplace_back(key, format);
    return format;
}

TextLines break_lines(std::wstring const &text,
                      TextStyle const &style,
                      int max_lines,
                      double width) {
    auto const format = text_format(style);
    TextLines result;
    result.all = make_layout(
       text,
       format.get(),
       width);
    DWRITE_TEXT_METRICS const whole = metrics(result.all.get());
    if (whole.lineCount <= static_cast<UINT32>(max_lines)) {
        result.size = {std::ceil(whole.width), std::ceil(whole.height)};
        return result;
    }
    std::vector<DWRITE_LINE_METRICS> lines(whole.lineCount);
    UINT32 count = 0;
    winrt::check_hresult(result.all->GetLineMetrics(
       lines.data(),
       whole.lineCount,
       &count));
    std::size_t start = 0;
    for (std::size_t i = 0; i + 1 < static_cast<std::size_t>(max_lines); ++i) {
        start += lines[i].length;
        result.last_top += lines[i].height;
    }
    // The rest of the paragraph. If it fits, the dots stand for the next paragraph.
    std::size_t const newline = text.find_first_of(L"\r\n", start);
    std::wstring const rest = newline == std::wstring::npos ? text.substr(start) : text.substr(start, newline - start) + L"…";
    result.last = make_layout(
       rest,
       format.get(),
       width);
    winrt::check_hresult(result.last->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
    com_ptr<IDWriteInlineObject> dots;
    winrt::check_hresult(Graphics::get().dwrite().CreateEllipsisTrimmingSign(
       format.get(),
       dots.put()));
    DWRITE_TRIMMING const trimming{
        DWRITE_TRIMMING_GRANULARITY_CHARACTER,
        0,
        0,
    };
    winrt::check_hresult(result.last->SetTrimming(&trimming, dots.get()));

    double const last_width = std::min<double>(metrics(result.last.get()).width, width);
    result.all = make_layout(
       std::wstring_view(text).substr(0, start),
       format.get(),
       width);
    double const first_width = start > 0 ? metrics(result.all.get()).width : 0;
    result.size = {
        std::min(width, std::ceil(std::max(first_width, last_width))),
        std::ceil(result.last_top + lines[static_cast<std::size_t>(max_lines) - 1].height),
    };
    return result;
}

void TextElement::set(std::string const &text,
                      TextStyle const &style,
                      int max_lines) {
    max_lines = std::max(1, max_lines);
    if (style_ == style && text_ == text && max_lines_ == max_lines) {
        return;
    }
    TextStyle const old = style_.value_or(TextStyle{});
    bool const same_size = style_ && text_ == text && max_lines_ == max_lines && old.size == style.size && old.weight == style.weight;
    if (text_ != text) {
        text_ = text;
        wide_ = wide(text);
    }
    style_ = style;
    max_lines_ = max_lines;
    drawn_scale_ = 0;
    if (!same_size) {
        ideal_.reset();
        smallest_.reset();
        last_.reset();
    }
}

Size TextElement::pick_size(Proposal proposal) {
    if (!ideal_) {
        ideal_ = size_at(kNoLimit);
    }
    if (!proposal.width || *proposal.width >= ideal_->width) {
        return *ideal_;
    }
    double const width = std::max(1.0, *proposal.width);
    std::optional<Measured> &known = width == 1 ? smallest_ : last_;
    if (!known || known->width != width) {
        known = {width, size_at(width)};
    }
    return known->size;
}

void TextElement::redraw() {
    drawn_scale_ = 0;
    if (window() != nullptr) {
        placed(nullptr);
    }
}

void TextElement::placed(Motion) {
    Size const size = frame().size; // not rect(), because that one can be a part of a pixel too narrow
    if (drawn_scale_ == scale() && drawn_size_ == size) {
        return;
    }
    drawn_scale_ = scale();
    drawn_size_ = size;
    auto const length = [&](double points) {
        return static_cast<LONG>(std::ceil((points + 2 * bleed()) * scale()));
    };
    surface_.draw({length(size.width), length(size.height)}, [&](ID2D1DeviceContext5 &context) {
        TextLines const lines = break_lines(
           wide_,
           *style_,
           max_lines_,
           size.width + 0.01);
        com_ptr<ID2D1SolidColorBrush> brush;
        winrt::check_hresult(context.CreateSolidColorBrush(
           d2d_color(style_->color.value_or(default_text_color())),
           brush.put()));
        D2D1_MATRIX_3X2_F base;
        context.GetTransform(&base);
        auto const factor = static_cast<float>(scale());
        context.SetTransform(D2D1::Matrix3x2F::Scale(factor, factor) * *D2D1::Matrix3x2F::ReinterpretBaseType(&base));
        auto const edge = static_cast<float>(bleed());
        context.DrawTextLayout(
           {edge, edge},
           lines.all.get(),
           brush.get(),
           D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
        if (lines.last) {
            context.DrawTextLayout(
               {edge, edge + static_cast<float>(lines.last_top)},
               lines.last.get(),
               brush.get(),
               D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
        }
    });
}

} // namespace composi::ui
