#include "text_input.hpp"

#include "composi/ui/platform/platform.hpp"
#include "loop.hpp"
#include "window.hpp"

#include <imm.h>
#include <richedit.h>
#include <textserv.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>

namespace composi::ui {
namespace {

constexpr LONG kHimetric = 2540; // of one inch

/// The pixels of one inch in the device context that RichEdit measures with. It does not follow the monitor of the window.
int device_dpi() {
    static int const dpi = [] {
        HDC const context = GetDC(nullptr);
        int const value = GetDeviceCaps(context, LOGPIXELSY);
        ReleaseDC(nullptr, context);
        return value;
    }();
    return dpi;
}

COLORREF color_ref(Color const &color) {
    WinColor const bytes = native(color);
    return RGB(
       bytes.R,
       bytes.G,
       bytes.B);
}

/// RichEdit ends a paragraph with "\r".
std::wstring to_control(std::wstring text) {
    std::erase(text, L'\r');
    std::ranges::replace(
       text,
       L'\n',
       L'\r');
    return text;
}

struct Library {
    PCreateTextServices create = nullptr;
    IID const *services = nullptr;
};
Library const &library() {
    static Library const loaded = [] {
        HMODULE const module = LoadLibraryExW(
           L"msftedit.dll",
           nullptr,
           LOAD_LIBRARY_SEARCH_SYSTEM32);
        winrt::check_pointer(module);
        return Library{reinterpret_cast<PCreateTextServices>(reinterpret_cast<void *>(GetProcAddress(
                          module,
                          "CreateTextServices"))),
                       reinterpret_cast<IID const *>(reinterpret_cast<void *>(GetProcAddress(
                          module,
                          "IID_ITextServices2")))};
    }();
    return loaded;
}

/// The controls that must draw again.
std::vector<TextBoxElement *> &elements() {
    static std::vector<TextBoxElement *> all;
    return all;
}
bool g_paint_is_scheduled = false;

} // namespace

/// Answers the questions of the RichEdit control. It lives until the control releases it, which can be after the element.
class TextHost : public ITextHost2 {
public:
    explicit TextHost(TextBoxElement &element)
        : element_(&element) {
        com_ptr<IUnknown> unknown;
        format_.cbSize = sizeof format_;
        paragraph_.cbSize = sizeof paragraph_;
        paragraph_.dwMask = PFM_ALIGNMENT;
        paragraph_.wAlignment = PFA_LEFT;
        update_format();
        winrt::check_hresult(library().create(
           nullptr,
           this,
           unknown.put()));
        winrt::check_hresult(unknown->QueryInterface(
           *library().services,
           reinterpret_cast<void **>(&services_)));
    }

    ITextServices2 &services() const {
        return *services_;
    }

    /// The element goes away.
    void disconnect() {
        for (auto const &[id, timer] : timers_) {
            KillTimer(nullptr, timer);
            timer_owners().erase(timer);
        }
        timers_.clear();
        services_->OnTxInPlaceDeactivate();
        element_ = nullptr;
        std::exchange(services_, nullptr)->Release();
    }

    /// Copies the look of the element to the formats.
    void update_format() {
        TextStyle const &style = element_->style_;
        format_.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR | CFM_WEIGHT | CFM_BOLD | CFM_CHARSET;
        format_.dwEffects = 0;
        format_.yHeight = static_cast<LONG>(std::lround(style.size * layout_scale * 1440 / device_dpi()));
        format_.crTextColor = color_ref(style.color.value_or(default_text_color()));
        format_.wWeight = static_cast<WORD>(native(style.weight));
        format_.bCharSet = DEFAULT_CHARSET;
        wcscpy_s(format_.szFaceName, L"Segoe UI Variable Text");
        paragraph_.wAlignment = element_->align_right_ ? PFA_RIGHT : PFA_LEFT;
    }
    RECT client() const {
        double const scale = element_->scale();
        Rect const rect = element_->rect_in_window();
        auto const pixels = [&](double points) {
            return static_cast<LONG>(std::lround(points * scale));
        };
        LONG const x = pixels(rect.origin.x);
        LONG const y = pixels(rect.origin.y);
        return {
            x,
            y,
            x + pixels(rect.size.width),
            y + pixels(rect.size.height),
        };
    }

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,
                                             void **object) noexcept override {
        static IID const host = {
            0xc5bdd8d0,
            0xd26e,
            0x11ce,
            {0xa8, 0x9e, 0x00, 0xaa, 0x00, 0x6c, 0xad, 0xc5},
        };
        static IID const host2 = {
            0x13e670f5,
            0x1a5a,
            0x11cf,
            {0xab, 0xeb, 0x00, 0xaa, 0x00, 0xb6, 0x5e, 0xa1},
        };
        if (id == IID_IUnknown || id == host || id == host2) {
            *object = static_cast<ITextHost2 *>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() noexcept override {
        return ++references_;
    }
    ULONG STDMETHODCALLTYPE Release() noexcept override {
        ULONG const left = --references_;
        if (left == 0) {
            delete this;
        }
        return left;
    }

private:
    virtual ~TextHost() = default;

    HWND window() const {
        return element_ != nullptr && element_->window() != nullptr ? element_->window()->handle() : nullptr;
    }
    bool is_multiline() const {
        return element_ != nullptr && (element_->kind_ == TextBoxElement::Kind::Editor || element_->kind_ == TextBoxElement::Kind::Selectable);
    }

    static std::unordered_map<UINT_PTR, std::pair<TextHost *, UINT>> &timer_owners() {
        static std::unordered_map<UINT_PTR, std::pair<TextHost *, UINT>> all;
        return all;
    }
    static void CALLBACK timer_fired(HWND,
                                     UINT,
                                     UINT_PTR timer,
                                     DWORD) noexcept {
        if (auto const found = timer_owners().find(timer); found != timer_owners().end()) {
            auto const [host, id] = found->second;
            host->element_->send(WM_TIMER, id);
        }
    }

    // Drawing.
    HDC TxGetDC() override {
        return GetDC(window());
    }
    INT TxReleaseDC(HDC context) override {
        return ReleaseDC(window(), context);
    }
    void TxInvalidateRect(LPCRECT,
                          BOOL) override {
        if (element_ != nullptr) {
            element_->need_paint();
        }
    }
    void TxViewChange(BOOL) override {
        TxInvalidateRect(nullptr, FALSE);
    }
    void TxScrollWindowEx(INT,
                          INT,
                          LPCRECT,
                          LPCRECT,
                          HRGN,
                          LPRECT,
                          UINT) override {
        TxInvalidateRect(nullptr, FALSE);
    }
    COLORREF TxGetSysColor(int index) override {
        if (index == COLOR_WINDOWTEXT) {
            return format_.crTextColor;
        }
        return index == COLOR_HIGHLIGHT ? color_ref(accent_color()) : index == COLOR_HIGHLIGHTTEXT ? RGB(255, 255, 255)
                                                                                                   : GetSysColor(index);
    }
    HRESULT TxGetBackStyle(TXTBACKSTYLE *style) override {
        *style = TXTBACK_TRANSPARENT;
        return S_OK;
    }

    // The scroll bars. The control has none, but it scrolls only if it has a range.
    BOOL TxShowScrollBar(INT,
                         BOOL) override {
        return TRUE;
    }
    BOOL TxEnableScrollBar(INT,
                           INT) override {
        return TRUE;
    }
    BOOL TxSetScrollRange(INT,
                          LONG,
                          INT,
                          BOOL) override {
        return TRUE;
    }
    BOOL TxSetScrollPos(INT,
                        INT,
                        BOOL) override {
        return TRUE;
    }
    HRESULT TxGetScrollBars(DWORD *bars) override {
        bool const scrolls = element_ != nullptr && element_->kind_ == TextBoxElement::Kind::Editor;
        *bars = is_multiline() ? (scrolls ? WS_VSCROLL | ES_AUTOVSCROLL : 0) : ES_AUTOHSCROLL;
        return S_OK;
    }

    // The cursor of the text. The one of Win32 is not visible above a composition visual, so the element draws it.
    BOOL TxCreateCaret(HBITMAP,
                       INT width,
                       INT height) override {
        if (element_ != nullptr) {
            element_->caret_rect_.right = element_->caret_rect_.left + std::max(1, width);
            element_->caret_rect_.bottom = element_->caret_rect_.top + height;
            element_->update_caret();
        }
        return TRUE;
    }
    BOOL TxShowCaret(BOOL show) override {
        if (element_ != nullptr) {
            element_->caret_is_shown_ = show != FALSE;
            element_->update_caret();
        }
        return TRUE;
    }
    BOOL TxSetCaretPos(INT x,
                       INT y) override {
        if (element_ != nullptr) {
            OffsetRect(
               &element_->caret_rect_,
               x - element_->caret_rect_.left,
               y - element_->caret_rect_.top);
            element_->update_caret();
        }
        return TRUE;
    }
    HRESULT TxDestroyCaret() override {
        TxShowCaret(FALSE);
        return S_OK;
    }
    HRESULT TxShowDropCaret(BOOL,
                            HDC,
                            LPCRECT) override {
        return S_OK;
    }

    BOOL TxSetTimer(UINT id,
                    UINT milliseconds) override {
        TxKillTimer(id);
        UINT_PTR const timer = SetTimer(
           nullptr,
           0,
           milliseconds,
           timer_fired);
        timers_[id] = timer;
        timer_owners()[timer] = {this, id};
        return timer != 0 ? TRUE : FALSE;
    }
    void TxKillTimer(UINT id) override {
        if (auto const node = timers_.extract(id); !node.empty()) {
            KillTimer(nullptr, node.mapped());
            timer_owners().erase(node.mapped());
        }
    }

    // The window keeps the pointer during a press, and it decides the focus and the shape of the pointer.
    void TxSetCapture(BOOL) override {}
    void TxSetFocus() override {}
    void TxSetCursor(HCURSOR,
                     BOOL) override {}
    HCURSOR TxSetCursor2(HCURSOR,
                         BOOL) override {
        return nullptr;
    }
    BOOL TxScreenToClient(LPPOINT point) override {
        return ScreenToClient(window(), point);
    }
    BOOL TxClientToScreen(LPPOINT point) override {
        return ClientToScreen(window(), point);
    }
    HRESULT TxActivate(LONG *old) override {
        *old = active_;
        active_ = 1;
        return S_OK;
    }
    HRESULT TxDeactivate(LONG state) override {
        active_ = state;
        return S_OK;
    }
    HRESULT TxGetWindow(HWND *result) override {
        *result = window();
        return *result != nullptr ? S_OK : E_FAIL;
    }
    HRESULT TxSetForegroundWindow() override {
        return S_OK;
    }
    BOOL TxIsDoubleClickPending() override {
        return FALSE;
    }

    HRESULT TxGetClientRect(LPRECT rect) override {
        *rect = element_ != nullptr ? client() : RECT{};
        return S_OK;
    }
    HRESULT TxGetViewInset(LPRECT rect) override {
        *rect = {};
        return S_OK;
    }
    HRESULT TxGetExtent(LPSIZEL extent) override {
        RECT const rect = element_ != nullptr ? client() : RECT{};
        *extent = {
            (rect.right - rect.left) * kHimetric / device_dpi(),
            (rect.bottom - rect.top) * kHimetric / device_dpi(),
        };
        return S_OK;
    }
    HRESULT TxGetHorzExtent(LONG *) override {
        return E_NOTIMPL;
    }
    HRESULT TxGetSelectionBarWidth(LONG *width) override {
        *width = 0;
        return S_OK;
    }

    HRESULT TxGetCharFormat(CHARFORMATW const **format) override {
        *format = &format_;
        return S_OK;
    }
    HRESULT TxGetParaFormat(PARAFORMAT const **format) override {
        *format = &paragraph_;
        return S_OK;
    }
    HRESULT OnTxCharFormatChange(CHARFORMATW const *) override {
        return S_OK;
    }
    HRESULT OnTxParaFormatChange(PARAFORMAT const *) override {
        return S_OK;
    }
    HRESULT TxGetMaxLength(DWORD *length) override {
        *length = INFINITE;
        return S_OK;
    }
    HRESULT TxGetPasswordChar(TCHAR *character) override {
        *character = L'\x25CF';
        return element_ != nullptr && element_->kind_ == TextBoxElement::Kind::Secure ? S_OK : S_FALSE;
    }
    HRESULT TxGetAcceleratorPos(LONG *position) override {
        *position = -1;
        return S_OK;
    }
    HRESULT TxGetPropertyBits(DWORD mask,
                              DWORD *bits) override {
        DWORD all = TXTBIT_D2DDWRITE | TXTBIT_D2DSUBPIXELLINES | TXTBIT_DISABLEDRAG | TXTBIT_HIDESELECTION;
        all |= is_multiline() ? TXTBIT_MULTILINE | TXTBIT_WORDWRAP : 0;
        if (element_ != nullptr) {
            all |= element_->kind_ == TextBoxElement::Kind::Secure ? TXTBIT_USEPASSWORD : 0;
            all |= element_->kind_ == TextBoxElement::Kind::Selectable || !element_->enabled_ ? TXTBIT_READONLY : 0;
        }
        *bits = all & mask;
        return S_OK;
    }
    HRESULT TxNotify(DWORD code,
                     void *) override {
        if (code == EN_CHANGE && element_ != nullptr) {
            element_->sizes_.clear();
            if (!element_->is_quiet_) {
                element_->changed();
            }
        }
        return S_OK;
    }
    HRESULT TxGetEditStyle(DWORD,
                           DWORD *) override {
        return E_NOTIMPL;
    }
    HRESULT TxGetWindowStyles(DWORD *,
                              DWORD *) override {
        return E_NOTIMPL;
    }
    HPALETTE TxGetPalette() override {
        return nullptr;
    }
    HRESULT TxGetEastAsianFlags(LONG *) override {
        return E_NOTIMPL;
    }
    void TxFreeTextServicesNotification() override {}
    HIMC TxImmGetContext() override {
        return ImmGetContext(window());
    }
    void TxImmReleaseContext(HIMC context) override {
        ImmReleaseContext(window(), context);
    }

    TextBoxElement *element_; // null after the element is gone
    ITextServices2 *services_ = nullptr;
    ULONG references_ = 1;
    LONG active_ = 0;
    CHARFORMAT2W format_{};
    PARAFORMAT2 paragraph_{};
    std::unordered_map<UINT, UINT_PTR> timers_;
};

TextBoxElement::TextBoxElement(Kind kind)
    : kind_(kind) {
    host_.attach(new TextHost(*this));
    send(EM_SETTEXTMODE, TM_PLAINTEXT | TM_MULTILEVELUNDO);
    send(
       EM_SETEVENTMASK,
       0,
       ENM_CHANGE);
    visual_.Children().InsertAtTop(surface_.sprite());
    visual_.Children().InsertAtTop(caret_);
    caret_.IsVisible(false);
    elements().push_back(this);
}

TextBoxElement::~TextBoxElement() {
    std::erase(elements(), this);
    host_->disconnect();
}

LRESULT TextBoxElement::send(UINT message,
                             WPARAM wparam,
                             LPARAM lparam) const {
    LRESULT result = 0;
    auto const keep = host_; // a message can run an action of the app
    keep->services().TxSendMessage(
       message,
       wparam,
       lparam,
       &result);
    return result;
}

std::wstring TextBoxElement::text() const {
    GETTEXTLENGTHEX const how{GTL_NUMCHARS | GTL_PRECISE, 1200};
    auto const length = static_cast<std::size_t>(std::max<LRESULT>(
       0,
       send(EM_GETTEXTLENGTHEX, reinterpret_cast<WPARAM>(&how))));
    std::wstring result(length + 1, L'\0');
    GETTEXTEX const options{
        static_cast<DWORD>(result.size() * sizeof(wchar_t)),
        GT_DEFAULT,
        1200,
        nullptr,
        nullptr,
    };
    result.resize(static_cast<std::size_t>(send(
       EM_GETTEXTEX,
       reinterpret_cast<WPARAM>(&options),
       reinterpret_cast<LPARAM>(result.data()))));
    std::ranges::replace(
       result,
       L'\r',
       L'\n');
    std::ranges::replace(
       result,
       L'\v',
       L'\n'); // Shift and Enter
    return result;
}

int TextBoxElement::line_count() const {
    return static_cast<int>(send(EM_GETLINECOUNT));
}

void TextBoxElement::replace_text(std::wstring const &text) {
    SETTEXTEX const how{ST_KEEPUNDO, 1200};
    std::wstring const content = to_control(text);
    is_quiet_ = true;
    send(EM_STOPGROUPTYPING); // Undo must not remove the text before this one too
    send(
       EM_SETTEXTEX,
       reinterpret_cast<WPARAM>(&how),
       reinterpret_cast<LPARAM>(content.c_str()));
    send(
       EM_SETSEL,
       content.size(),
       static_cast<LPARAM>(content.size()));
    is_quiet_ = false;
    sizes_.clear();
    need_paint();
}

void TextBoxElement::reset_text(std::wstring const &text) {
    std::wstring const content = to_control(text);
    is_quiet_ = true;
    send(
       WM_SETTEXT,
       0,
       reinterpret_cast<LPARAM>(content.c_str()));
    send(EM_EMPTYUNDOBUFFER);
    is_quiet_ = false;
    sizes_.clear();
    need_paint();
}

void TextBoxElement::set_enabled(bool enabled) {
    if (std::exchange(enabled_, enabled) != enabled) {
        host_->services().OnTxPropertyBitsChange(TXTBIT_READONLY, enabled ? 0 : TXTBIT_READONLY);
        if (!enabled && window() != nullptr && window()->focused() == this) {
            window()->set_focus(nullptr);
        }
    }
    double const alpha = style_.color.value_or(default_text_color()).alpha; // RichEdit knows only opaque colors
    visual_.Opacity(static_cast<float>(alpha * (enabled ? 1 : 0.4)));
}

void TextBoxElement::set_look(std::string const &placeholder,
                              TextStyle const &style,
                              bool align_right) {
    std::wstring const next = wide(placeholder);
    if (next == placeholder_ && style == style_ && align_right == align_right_) {
        return;
    }
    placeholder_ = next;
    style_ = style;
    align_right_ = align_right;
    redraw();
}

void TextBoxElement::redraw() {
    host_->update_format();
    is_quiet_ = true;
    host_->services().OnTxPropertyBitsChange(
       TXTBIT_CHARFORMATCHANGE | TXTBIT_PARAFORMATCHANGE,
       TXTBIT_CHARFORMATCHANGE | TXTBIT_PARAFORMATCHANGE);
    is_quiet_ = false;
    sizes_.clear();
    caret_.Brush(Graphics::get().compositor().CreateColorBrush(native([&] {
        Color color = style_.color.value_or(default_text_color());
        color.alpha = 1; // the visual around it has the alpha
        return color;
    }())));
    set_enabled(enabled_);
    need_paint();
}

Size TextBoxElement::measure_text(double width) const {
    if (sizes_scale_ != layout_scale) {
        sizes_scale_ = layout_scale;
        const_cast<TextBoxElement *>(this)->redraw(); // the font has another size in pixels now
    }
    width = std::clamp(
       width,
       1.0,
       20000.0);
    for (auto const &[known, size] : sizes_) {
        if (known == width) {
            return size;
        }
    }
    // The natural size of RichEdit does not match the lines that it draws. It draws with DirectWrite, so DirectWrite measures.
    TextLines const lines = break_lines(
       text(),
       style_,
       kUnlimited,
       width);
    // The frame is one point wider than the text, because the control can break a line that fits exactly.
    Size const size{std::min(width, std::ceil(lines.size.width) + 1), std::ceil(lines.size.height)};
    if (sizes_.size() == 8) { // a resize of the window gives a new width each time
        sizes_.erase(sizes_.begin());
    }
    sizes_.emplace_back(width, size);
    return size;
}

double TextBoxElement::line_height() const {
    return std::ceil(break_lines(
                        L"X",
                        style_,
                        kUnlimited,
                        1000)
                        .size.height);
}

void TextBoxElement::placed(Motion) {
    if (sizes_scale_ != layout_scale) {
        measure_text(rect().size.width);
    }
    sync_place();
}

void TextBoxElement::sync_place() {
    if (window() == nullptr) {
        return;
    }
    RECT const client = host_->client();
    if (EqualRect(&client, &synced_) != 0) {
        return;
    }
    bool const is_first = IsRectEmpty(&synced_) != 0;
    bool const new_size = client.right - client.left != synced_.right - synced_.left || client.bottom - client.top != synced_.bottom - synced_.top;
    OffsetRect(
       &caret_rect_,
       client.left - synced_.left,
       client.top - synced_.top);
    synced_ = client;
    if (is_first) {
        host_->services().OnTxInPlaceActivate(&client);
    }
    host_->services().OnTxPropertyBitsChange(
       TXTBIT_CLIENTRECTCHANGE | TXTBIT_EXTENTCHANGE,
       TXTBIT_CLIENTRECTCHANGE | TXTBIT_EXTENTCHANGE);
    if (new_size) {
        need_paint();
    }
    update_caret();
}

void TextBoxElement::need_paint() {
    dirty_ = true;
    if (!std::exchange(g_paint_is_scheduled, true)) {
        run_later([] {
            paint_all();
        });
    }
}

void TextBoxElement::paint_all() {
    g_paint_is_scheduled = false;
    for (TextBoxElement *element : elements()) {
        if (element->dirty_ && element->window() != nullptr) {
            element->dirty_ = false;
            element->paint();
        }
    }
}

void TextBoxElement::paint() {
    sync_place();
    RECT const client = host_->client();
    SIZE const size{client.right - client.left, client.bottom - client.top};
    if (size.cx <= 0 || size.cy <= 0) {
        return;
    }
    surface_.sprite().Size({static_cast<float>(size.cx), static_cast<float>(size.cy)});
    bool const shows_placeholder = !placeholder_.empty() && text().empty();
    surface_.draw(size, [&](ID2D1DeviceContext5 &context) {
        D2D1_MATRIX_3X2_F base;
        context.GetTransform(&base);
        D2D1::Matrix3x2F const &moved = *D2D1::Matrix3x2F::ReinterpretBaseType(&base);
        if (shows_placeholder) {
            com_ptr<ID2D1SolidColorBrush> brush;
            Color color = style_.color.value_or(default_text_color());
            color.alpha = 0.45; // the visual has the alpha of the text
            winrt::check_hresult(context.CreateSolidColorBrush(d2d_color(color), brush.put()));
            auto const zoom = static_cast<float>(scale());
            TextLines const lines = break_lines(
               placeholder_,
               style_,
               kUnlimited,
               rect().size.width);
            lines.all->SetTextAlignment(align_right_ ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
            context.SetTransform(D2D1::Matrix3x2F::Scale(zoom, zoom) * moved);
            context.DrawTextLayout(
               {0, 0},
               lines.all.get(),
               brush.get());
        }
        // The control draws at its place in the window, and it divides each length by the scale of its device context.
        float const factor = static_cast<float>(device_dpi()) / 96;
        context.SetTransform(D2D1::Matrix3x2F::Scale(factor, factor) * D2D1::Matrix3x2F::Translation(static_cast<float>(-client.left), static_cast<float>(-client.top)) * moved);
        RECTL const bounds{
            client.left,
            client.top,
            client.right,
            client.bottom,
        };
        host_->services().TxDrawD2D(
           &context,
           &bounds,
           nullptr,
           TXTVIEW_ACTIVE);
    });
}

void TextBoxElement::update_caret() {
    bool const on = caret_is_shown_ && window() != nullptr && window()->focused() == this && window()->is_active() && kind_ != Kind::Selectable;
    caret_.IsVisible(on);
    if (!on) {
        return;
    }
    RECT const client = host_->client();
    // A thin line that stays inside the frame, also at the end of a full line.
    auto const width = static_cast<LONG>(std::max(1.0, std::round(scale())));
    LONG const x = std::clamp(
       caret_rect_.left - client.left,
       0L,
       std::max(0L, client.right - client.left - width));
    caret_.Offset({
        static_cast<float>(x),
        static_cast<float>(caret_rect_.top - client.top),
        0,
    });
    caret_.Size({
        static_cast<float>(width),
        static_cast<float>(caret_rect_.bottom - caret_rect_.top),
    });
    // Each change starts the blink again, so the cursor is visible while the user writes.
    UINT const blink = GetCaretBlinkTime();
    if (blink == 0 || blink == INFINITE) {
        caret_.Opacity(1);
        return;
    }
    wuc::Compositor const &compositor = Graphics::get().compositor();
    auto const step = compositor.CreateStepEasingFunction(1);
    auto const animation = compositor.CreateScalarKeyFrameAnimation();
    animation.InsertKeyFrame(0, 1);
    animation.InsertKeyFrame(
       0.5F,
       0,
       step);
    animation.InsertKeyFrame(
       1,
       1,
       step);
    animation.Duration(std::chrono::milliseconds(2 * blink));
    animation.IterationBehavior(wuc::AnimationIterationBehavior::Forever);
    caret_.StartAnimation(L"Opacity", animation);
}

void TextBoxElement::send_pointer(UINT message,
                                  Pointer const &pointer) {
    sync_place();
    RECT const client = host_->client();
    auto const x = static_cast<int>(std::lround(pointer.at.x * scale())) + client.left;
    auto const y = static_cast<int>(std::lround(pointer.at.y * scale())) + client.top;
    send(
       message,
       pointer.keys,
       MAKELPARAM(x, y));
}

bool TextBoxElement::press(Pointer const &pointer) {
    if (enabled_) {
        send_pointer(pointer.clicks % 2 == 0 ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN, pointer);
    }
    return true;
}

void TextBoxElement::drag(Pointer const &pointer) {
    if (enabled_) {
        send_pointer(WM_MOUSEMOVE, pointer);
    }
}

void TextBoxElement::release(Pointer const &pointer) {
    if (enabled_) {
        send_pointer(WM_LBUTTONUP, pointer);
    }
}

bool TextBoxElement::secondary_press(Pointer const &pointer) {
    if (!enabled_ || window() == nullptr) {
        return true;
    }
    CHARRANGE selection{};
    send(
       EM_EXGETSEL,
       0,
       reinterpret_cast<LPARAM>(&selection));
    bool const has_selection = selection.cpMin != selection.cpMax && kind_ != Kind::Secure;
    bool const can_edit = kind_ != Kind::Selectable;
    HMENU const menu = CreatePopupMenu();
    auto const add = [&](UINT command,
                         wchar_t const *title,
                         bool enabled) {
        AppendMenuW(
           menu,
           MF_STRING | (enabled ? MF_ENABLED : MF_GRAYED),
           command,
           title);
    };
    if (can_edit) {
        add(
           WM_UNDO,
           L"Undo",
           send(EM_CANUNDO) != 0);
        AppendMenuW(
           menu,
           MF_SEPARATOR,
           0,
           nullptr);
        add(
           WM_CUT,
           L"Cut",
           has_selection);
    }
    add(
       WM_COPY,
       L"Copy",
       has_selection);
    if (can_edit) {
        add(
           WM_PASTE,
           L"Paste",
           send(EM_CANPASTE) != 0);
    }
    AppendMenuW(
       menu,
       MF_SEPARATOR,
       0,
       nullptr);
    add(
       EM_SETSEL,
       L"Select all",
       true);
    Point const at = window()->to_screen(rect_in_window().origin + pointer.at);
    auto const alive = weak(); // an update can remove this element while the menu is open
    auto const command = static_cast<UINT>(TrackPopupMenu(
       menu,
       TPM_RETURNCMD | TPM_RIGHTBUTTON,
       static_cast<int>(at.x),
       static_cast<int>(at.y),
       0,
       window()->handle(),
       nullptr));
    DestroyMenu(menu);
    if (command != 0 && !alive.expired()) {
        send(
           command,
           0,
           command == EM_SETSEL ? -1 : 0);
    }
    return true;
}

bool TextBoxElement::wheel(Point distance,
                           bool) {
    if (kind_ != Kind::Editor || distance.y == 0) {
        return false;
    }
    POINT before{};
    POINT after{};
    send(
       EM_GETSCROLLPOS,
       0,
       reinterpret_cast<LPARAM>(&before));
    after = {before.x, before.y + static_cast<LONG>(std::lround(distance.y * scale()))};
    LONG max = 0;
    LONG page = 0;
    host_->services().TxGetVScroll(
       nullptr,
       &max,
       nullptr,
       &page,
       nullptr);
    after.y = std::clamp(
       after.y,
       0L,
       std::max(0L, max - page));
    if (after.y == before.y) {
        return false; // the scroll around the input gets it
    }
    send(
       EM_SETSCROLLPOS,
       0,
       reinterpret_cast<LPARAM>(&after));
    need_paint();
    return true;
}

void TextBoxElement::focus_changed(bool focused) {
    sync_place();
    if (focused) {
        host_->services().OnTxUIActivate();
        send(WM_SETFOCUS);
    } else {
        send(WM_KILLFOCUS);
        host_->services().OnTxUIDeactivate();
    }
    update_caret();
    need_paint(); // for the selection
}

bool TextBoxElement::takes_key(KeyPress const &press) const {
    std::string const &key = press.key;
    bool const moves = key == kLeftKey || key == kRightKey || key == kHomeKey || key == kEndKey;
    bool const moves_lines = key == kUpKey || key == kDownKey || key == kPageUpKey || key == kPageDownKey;
    if (key.empty() || key == kTabKey || key == kEscapeKey || press.option) {
        return false;
    }
    if (kind_ == Kind::Selectable) {
        return press.command ? key == "c" || key == "a" : press.shift && (moves || moves_lines);
    }
    if (moves_lines || key == kReturnKey) {
        return kind_ == Kind::Editor;
    }
    if (press.command) {
        return moves || key == kBackspaceKey || key == kDeleteKey || (key.size() == 1 && std::string_view("acvxzy").contains(key[0]));
    }
    return true;
}

std::optional<LRESULT> TextBoxElement::text_message(MSG const &message) {
    if (!enabled_) {
        return std::nullopt;
    }
    if (message.message == WM_CHAR && (message.wParam < L' ' || message.wParam == 0x7F) && message.wParam != VK_BACK && (message.wParam != VK_RETURN || kind_ != Kind::Editor)) {
        return 0; // Tab, Escape, or a letter with Ctrl. WM_KEYDOWN did the work already
    }
    sync_place();
    LRESULT result = 0;
    auto const keep = host_;
    HRESULT const handled = keep->services().TxSendMessage(
       message.message,
       message.wParam,
       message.lParam,
       &result);
    return handled == S_FALSE && message.message != WM_CHAR && message.message != WM_KEYDOWN ? std::nullopt : std::optional(result);
}

com_ptr<IDropTarget> TextBoxElement::drop_target() const {
    com_ptr<IDropTarget> target;
    if (enabled_ && kind_ != Kind::Selectable) {
        host_->services().TxGetDropTarget(target.put());
    }
    return target;
}

void TextInputElement::set(State<std::string> const &state,
                           std::string const &text,
                           std::function<void()> on_submit) {
    bool const same = state_ && state_->cell() == state.cell();
    state_.emplace(state);
    on_submit_ = std::move(on_submit);
    show_if_new(text, same);
}

void TextInputElement::changed() {
    if (state_) {
        *state_ = narrow(text());
    }
}

bool TextInputElement::key(KeyPress const &press) {
    // Shift and Enter always make a new line in an editor.
    if (press.key != kReturnKey || press.command || press.option || (kind() == Kind::Editor && press.shift) || !on_submit_ || !is_enabled()) {
        return false;
    }
    std::function<void()> const action = on_submit_; // a copy, because the action can replace the original
    action();
    // The action often clears the text. If the last change is not committed yet, the State sees no difference and sends no update.
    show_if_new(state_->peek(), true);
    return true;
}

void TextInputElement::show_if_new(std::string const &text,
                                   bool undo) {
    std::wstring next = wide(text);
    std::erase(next, L'\r');
    // An equal text must not move the cursor.
    if (next != this->text()) {
        undo ? replace_text(next) : reset_text(next);
    }
}

Size TextFieldElement::pick_size(Proposal proposal) {
    return {proposal.width.value_or(160), line_height()};
}

Size TextEditorElement::pick_size(Proposal proposal) {
    double const width = proposal.width.value_or(160);
    if (!max_lines) {
        return {width, proposal.height.value_or(80)};
    }
    // A stack asks for the sizes at no width and at all the width only to compare the widths.
    double const height = std::max(
       line_height(),
       measure_text(width > 0 && width != kInfinity ? width : kInfinity).height);
    return {width, std::min(height, std::ceil(line_height() * *max_lines))};
}

void SelectableTextElement::set(std::string const &text,
                                TextStyle const &style) {
    std::wstring next = wide(text);
    std::erase(next, L'\r');
    if (next != this->text()) { // an equal text must not clear the selection
        reset_text(next);
    }
    set_look(
       "",
       style,
       false);
}

Size SelectableTextElement::pick_size(Proposal proposal) {
    Size size = measure_text(proposal.width.value_or(kInfinity));
    return size;
}

} // namespace composi::ui
