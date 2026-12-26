#include "window.hpp"

#include "accessibility.hpp"
#include "app.hpp"
#include "drag_box.hpp"
#include "drag_drop.hpp"
#include "focus.hpp"
#include "hover.hpp"
#include "input.hpp"
#include "loop.hpp"
#include "menu.hpp"
#include "moving_shape.hpp"
#include "placer.hpp"
#include "popup.hpp"
#include "presentation.hpp"
#include "scroll.hpp"
#include "text_input.hpp"

#include "composi/composition/build_context.hpp"
#include "composi/composition/component.hpp"
#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/platform.hpp"
#include "composi/ui/platform/system_tray.hpp"
#include "composi/ui/platform/undo_element.hpp"
#include "composi/ui/platform/window_content.hpp"

#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <windows.ui.composition.interop.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

constexpr DWORD kStyle = WS_OVERLAPPEDWINDOW;
constexpr DWORD kExStyle = WS_EX_NOREDIRECTIONBITMAP; // the window has only composition visuals
constexpr double kDragDistance = 4;                   // of the pointer, before a press becomes a drag
constexpr double kWheelStep = 100;                    // the points for one step of a wheel
constexpr double kTopEdge = 32;                       // moves a window without a title bar and without a WindowDragBox
constexpr Size kNativeButtons{3 * 46, 32};            // the size in a normal title bar

/// The nodes of a Window: the menus of the MenuBar, if the window shows them, and the content.
struct WindowMenuNode : layout::WrapperNode {
    using WrapperNode::WrapperNode;
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<WindowMenuElement>();
    }
};

struct WindowNode : layout::LayoutNode {
    WindowOptions options;
    NodeBuilder content;
    WindowNode(WindowOptions o,
               NodeBuilder c)
        : options(std::move(o)),
          content(std::move(c)) {}
    NodeList build_content() const override {
        NodeList nodes = window_content(
           content,
           options,
           {
               .visible = !options.title_bar,
               .edge = Align::End,
               .width = kNativeButtons.width,
               .height = kNativeButtons.height,
           });
        if (options.title_bar) {
            nodes.push_back(component([] {
                                if (NodePtr menu = window_menu()) {
                                    BuildContext::emit(std::make_shared<WindowMenuNode>(std::move(menu)));
                                }
                            }).release());
        }
        return nodes;
    }
    std::size_t identity_salt() const override {
        return content.identity();
    }
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<WindowElement>();
    }
    void update(layout::Element &element) const override {
        static_cast<WindowElement &>(element).set(options);
    }
};

struct PanelNode : WindowNode {
    TrayPanelKind kind;
    std::shared_ptr<TrayAnchor const> icon;
    PanelNode(TrayPanelKind k,
              std::shared_ptr<TrayAnchor const> i,
              WindowOptions o,
              NodeBuilder c)
        : WindowNode(std::move(o), std::move(c)),
          kind(k),
          icon(std::move(i)) {}
    NodeList build_content() const override {
        return window_content(
           content,
           options,
           {});
    }
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<WindowElement>(icon, kind);
    }
};

bool is_menu(layout::Element const &element) {
    return dynamic_cast<WindowMenuElement const *>(&element) != nullptr;
}

template <class Function>
void for_each_visual(layout::Element const &element,
                     Function const &function) {
    for (layout::Element *child : element.children()) {
        if (auto *visual = dynamic_cast<Visual *>(child)) {
            function(*visual);
        }
        for_each_visual(*child, function);
    }
}

/// Finds the front-most Visual at a place, which counts from the content of the Visual around `element`.
Visual *find_hit(layout::Element const &element,
                 Point at) {
    auto const children = element.children();
    for (auto it = children.rbegin(); it != children.rend(); ++it) {
        if (dynamic_cast<OverlayElement *>(*it) != nullptr) {
            continue;
        }
        auto *visual = dynamic_cast<Visual *>(*it);
        if (visual == nullptr) {
            if (Visual *found = find_hit(**it, at)) {
                return found;
            }
            continue;
        }
        if (visual->window() == nullptr || visual->hits() == Visual::Hits::Nothing) {
            continue;
        }
        Point const local = at - visual->rect().origin;
        bool const inside = visual->has_point(local);
        if (visual->cuts_content() && !inside) {
            continue;
        }
        if (inside && visual->covers_content(local)) {
            return visual;
        }
        if (Visual *found = find_hit(**it, local - visual->content_offset())) {
            return found;
        }
        if (inside && visual->hits() == Visual::Hits::All) {
            return visual;
        }
    }
    return nullptr;
}

/// The stops of Tab, in the reading order.
void collect_stops(layout::Element const &element,
                   std::vector<Visual *> &found) {
    for (layout::Element *child : element.children()) {
        if (dynamic_cast<OverlayElement *>(child) != nullptr) {
            continue;
        }
        if (auto *visual = dynamic_cast<Visual *>(child); visual != nullptr && visual->window() != nullptr && visual->is_tab_stop()) {
            found.push_back(visual);
        }
        collect_stops(*child, found);
    }
}

Point local_point(Visual const &visual,
                  Point at) {
    return at - visual.rect_in_window().origin;
}

HCURSOR load_cursor(CursorShape shape) {
    switch (shape) {
    case CursorShape::Arrow:
        return LoadCursorW(nullptr, IDC_ARROW);
    case CursorShape::Hand:
    case CursorShape::Grab: // Windows has no open hand
        return LoadCursorW(nullptr, IDC_HAND);
    case CursorShape::Text:
        return LoadCursorW(nullptr, IDC_IBEAM);
    case CursorShape::Crosshair:
        return LoadCursorW(nullptr, IDC_CROSS);
    case CursorShape::NotAllowed:
        return LoadCursorW(nullptr, IDC_NO);
    case CursorShape::Grabbing:
        return LoadCursorW(nullptr, IDC_SIZEALL);
    case CursorShape::ResizeHorizontal:
        return LoadCursorW(nullptr, IDC_SIZEWE);
    case CursorShape::ResizeVertical:
        return LoadCursorW(nullptr, IDC_SIZENS);
    }
    return LoadCursorW(nullptr, IDC_ARROW);
}

} // namespace

Chain Window(WindowOptions options,
             NodeBuilder content) {
    return Chain{std::make_shared<WindowNode>(std::move(options), std::move(content))};
}

Chain tray_panel(TrayPanelKind kind,
                 std::shared_ptr<TrayAnchor const> anchor,
                 std::function<void()> close,
                 NodeBuilder content) {
    return Chain{std::make_shared<PanelNode>(
       kind,
       std::move(anchor),
       WindowOptions{.on_close = std::move(close)},
       std::move(content))};
}

/// A line around the element that has the focus from the keyboard. It is inside the visual of the element, so it moves with it.
struct FocusRing {
    wuc::ShapeVisual visual = Graphics::get().compositor().CreateShapeVisual();
    ColorBrush brush;
    RoundRect rect;
    FocusRing() {
        wuc::CompositionSpriteShape const shape = Graphics::get().compositor().CreateSpriteShape(rect.geometry);
        shape.StrokeBrush(brush.brush);
        visual.Shapes().Append(shape);
    }
};

/// The help text. It is a native window, because it can be outside of the window.
class WindowElement::Tooltip {
public:
    Tooltip() = default;
    ~Tooltip() {
        if (handle_ != nullptr) {
            DestroyWindow(handle_);
        }
    }
    Tooltip(Tooltip const &) = delete;
    Tooltip &operator=(Tooltip const &) = delete;

    /// Shows `text` after the pointer rests. An empty text hides it.
    void set(HWND window,
             std::string const &text) {
        if (text == text_) {
            return;
        }
        text_ = text;
        ++count_;
        hide();
        if (text.empty()) {
            return;
        }
        run_after(0.6, [this, window, count = count_, alive = std::weak_ptr<int>(alive_)] {
            if (!alive.expired() && count == count_) {
                show(window);
            }
        });
    }

private:
    TTTOOLINFOW info() const {
        TTTOOLINFOW result{};
        result.cbSize = TTTOOLINFOW_V1_SIZE; // each version of the library accepts it
        result.uFlags = TTF_TRACK | TTF_ABSOLUTE;
        return result;
    }
    void show(HWND window) {
        if (handle_ == nullptr) {
            make(window);
        }
        std::wstring text = wide(text_);
        TTTOOLINFOW tool = info();
        tool.hwnd = window;
        tool.lpszText = text.data();
        SendMessageW(
           handle_,
           TTM_UPDATETIPTEXTW,
           0,
           reinterpret_cast<LPARAM>(&tool));
        SetWindowTheme(
           handle_,
           system_is_dark() ? L"DarkMode_Explorer" : nullptr,
           nullptr);
        POINT at{};
        GetCursorPos(&at);
        SendMessageW(
           handle_,
           TTM_TRACKPOSITION,
           0,
           MAKELPARAM(
              at.x,
              at.y + GetSystemMetricsForDpi(SM_CYCURSOR, GetDpiForWindow(window)) * 2 / 3));
        SendMessageW(
           handle_,
           TTM_TRACKACTIVATE,
           TRUE,
           reinterpret_cast<LPARAM>(&tool));
        window_ = window;
    }
    void hide() {
        if (window_ != nullptr) {
            TTTOOLINFOW tool = info();
            tool.hwnd = window_;
            SendMessageW(
               handle_,
               TTM_TRACKACTIVATE,
               FALSE,
               reinterpret_cast<LPARAM>(&tool));
            window_ = nullptr;
        }
    }
    void make(HWND window) {
        // A program without a manifest gets the old controls. The shell has a manifest for the new ones, so the tooltip uses that.
        std::wstring folder(MAX_PATH, L'\0');
        folder.resize(GetSystemDirectoryW(folder.data(), MAX_PATH));
        ACTCTXW context{};
        context.cbSize = sizeof context;
        context.dwFlags = ACTCTX_FLAG_RESOURCE_NAME_VALID | ACTCTX_FLAG_ASSEMBLY_DIRECTORY_VALID;
        context.lpSource = L"shell32.dll";
        context.lpAssemblyDirectory = folder.c_str();
        context.lpResourceName = MAKEINTRESOURCEW(124);
        HANDLE const theme = CreateActCtxW(&context);
        ULONG_PTR cookie = 0;
        bool const active = theme != INVALID_HANDLE_VALUE && ActivateActCtx(theme, &cookie) != FALSE;
        INITCOMMONCONTROLSEX const controls{sizeof controls, ICC_BAR_CLASSES};
        InitCommonControlsEx(&controls);
        handle_ = CreateWindowExW(
           WS_EX_TOPMOST | WS_EX_TRANSPARENT,
           TOOLTIPS_CLASSW,
           nullptr,
           WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
           CW_USEDEFAULT,
           CW_USEDEFAULT,
           CW_USEDEFAULT,
           CW_USEDEFAULT,
           window,
           nullptr,
           nullptr,
           nullptr);
        TTTOOLINFOW tool = info();
        tool.hwnd = window;
        std::wstring empty;
        tool.lpszText = empty.data();
        SendMessageW(
           handle_,
           TTM_ADDTOOLW,
           0,
           reinterpret_cast<LPARAM>(&tool));
        SendMessageW(
           handle_,
           TTM_SETMAXTIPWIDTH,
           0,
           400); // or a long text has only one line
        if (active) {
            DeactivateActCtx(0, cookie);
        }
    }

    HWND handle_ = nullptr;
    HWND window_ = nullptr; // while the text is visible
    std::string text_;
    unsigned count_ = 0;
    std::shared_ptr<int> alive_ = std::make_shared<int>();
};

DWORD WindowElement::style() const {
    return is_panel() ? WS_POPUP : kStyle;
}

DWORD WindowElement::extended_style() const {
    return is_panel() ? kExStyle | WS_EX_TOOLWINDOW | WS_EX_TOPMOST : kExStyle; // a tool window has no button in the taskbar
}

WindowElement::WindowElement(std::shared_ptr<TrayAnchor const> icon,
                             TrayPanelKind kind)
    : icon_(std::move(icon)),
      kind_(kind),
      tooltip_(std::make_unique<Tooltip>()) {
    static wchar_t const *const name = [] {
        WNDCLASSEXW type{};
        type.cbSize = sizeof type;
        type.lpfnWndProc = handle_message;
        type.hInstance = GetModuleHandleW(nullptr);
        type.hIcon = LoadIconW(type.hInstance, MAKEINTRESOURCEW(1)); // the one of the program, if it has one
        type.lpszClassName = L"composi.window";
        winrt::check_bool(RegisterClassExW(&type));
        return type.lpszClassName;
    }();
    // Without this, the first layout has the size for the scale of the main monitor.
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    handle_ = CreateWindowExW(
       extended_style(),
       name,
       L"",
       style(),
       CW_USEDEFAULT,
       CW_USEDEFAULT,
       100,
       100,
       nullptr,
       nullptr,
       GetModuleHandleW(nullptr),
       nullptr);
    winrt::check_pointer(handle_);
    scale_ = GetDpiForWindow(handle_) / 96.0;
    SetWindowLongPtrW(
       handle_,
       GWLP_USERDATA,
       reinterpret_cast<LONG_PTR>(this));
    resize({options_.width, options_.height});

    wuc::Compositor const &compositor = Graphics::get().compositor();
    auto const interop = compositor.as<ABI::Windows::UI::Composition::Desktop::ICompositorDesktopInterop>();
    winrt::check_hresult(interop->CreateDesktopWindowTarget(
       handle_,
       FALSE,
       reinterpret_cast<ABI::Windows::UI::Composition::Desktop::IDesktopWindowTarget **>(winrt::put_abi(target_))));
    root_.RelativeSizeAdjustment({1, 1});
    root_.Children().InsertAtTop(content_);
    root_.Children().InsertAtTop(buttons_.visual());
    target_.Root(root_);
    apply_theme();
    if (is_panel()) {
        DWM_WINDOW_CORNER_PREFERENCE const corners = DWMWCP_ROUND;
        DwmSetWindowAttribute(
           handle_,
           DWMWA_WINDOW_CORNER_PREFERENCE,
           &corners,
           sizeof corners); // also gives it a shadow. It needs Windows 11
    }

    drop_target_ = winrt::make_self<WindowDropTarget>(*this);
    RegisterDragDrop(handle_, drop_target_.get());
}

WindowElement::~WindowElement() {
    // The reconciler deletes the elements inside a window first.
    drop_target_->disconnect();
    RevokeDragDrop(handle_);
    if (accessibility_ != nullptr) {
        disconnect_provider(*accessibility_);
    }
    SetWindowLongPtrW(
       handle_,
       GWLP_USERDATA,
       0);
    target_.Root(nullptr);
    tooltip_.reset();
    DestroyWindow(handle_);
}

Size WindowElement::size() const {
    RECT rect{};
    GetClientRect(handle_, &rect);
    return {static_cast<double>(rect.right) / scale_, static_cast<double>(rect.bottom) / scale_};
}

SIZE WindowElement::window_size(Size content) const {
    RECT rect{
        0,
        0,
        static_cast<LONG>(std::lround(content.width * scale_)),
        static_cast<LONG>(std::lround(content.height * scale_)),
    };
    AdjustWindowRectExForDpi(
       &rect,
       style(),
       FALSE,
       extended_style(),
       static_cast<UINT>(std::lround(scale_ * 96)));
    if (!options_.title_bar) {
        rect.top = 0; // the content starts at the top edge
    }
    return {rect.right - rect.left, rect.bottom - rect.top};
}

void WindowElement::resize(Size content) {
    SIZE const size = window_size(content);
    SetWindowPos(
       handle_,
       nullptr,
       0,
       0,
       size.cx,
       size.cy,
       SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void WindowElement::set(WindowOptions const &options) {
    WindowOptions const old = std::exchange(options_, options);
    if (is_panel()) {
        return; // the content decides the size
    }
    Size const min{options.min_width.value_or(0), options.min_height.value_or(0)};
    Size const max{
        std::max(min.width, options.max_width.value_or(kInfinity)),
        std::max(min.height, options.max_height.value_or(kInfinity)),
    };
    bool const new_size = options.width != old.width || options.height != old.height;
    bool const new_limits = options.min_width != old.min_width || options.min_height != old.min_height || options.max_width != old.max_width || options.max_height != old.max_height;
    if (new_size || new_limits || options.title_bar != old.title_bar) {
        Size const size = new_size ? Size{options.width, options.height} : this->size();
        resize({
            std::clamp(
               size.width,
               min.width,
               max.width),
            std::clamp(
               size.height,
               min.height,
               max.height),
        });
    }
    if (options.title != old.title) {
        SetWindowTextW(handle_, wide(options.title).c_str());
    }
}

void WindowElement::fit_panel() {
    std::optional<Rect> const icon = icon_->frame ? icon_->frame() : std::nullopt; // in pixels
    POINT center{};
    GetCursorPos(&center);
    if (icon) {
        center = {
            static_cast<LONG>(icon->origin.x + icon->size.width / 2),
            static_cast<LONG>(icon->origin.y + icon->size.height / 2),
        };
    }
    MONITORINFO monitor{};
    monitor.cbSize = sizeof monitor;
    GetMonitorInfoW(MonitorFromPoint(center, MONITOR_DEFAULTTONEAREST), &monitor);
    RECT const &free = monitor.rcWork; // without the taskbar
    // The first pass can move the panel to a monitor with another scale.
    for (int pass = 0; pass < 2; ++pass) {
        double const scale = scale_;
        layout_scale = scale;
        auto const points = [=](double x,
                                double y,
                                double width,
                                double height) {
            return Rect{
                {x / scale, y / scale},
                {width / scale, height / scale},
            };
        };
        Rect const space = points(
           free.left,
           free.top,
           free.right - free.left,
           free.bottom - free.top);
        Rect const anchor = icon ? points(icon->origin.x, icon->origin.y, icon->size.width, icon->size.height) : points(center.x, center.y, 0, 0);
        reset();
        Size const size = tray_panel_size(*this, space.size);
        Point const at = tray_panel_place(
           kind_,
           anchor,
           size,
           space);
        SetWindowPos(
           handle_,
           nullptr,
           static_cast<int>(std::lround(at.x * scale)),
           static_cast<int>(std::lround(at.y * scale)),
           static_cast<int>(std::ceil(size.width * scale)),
           static_cast<int>(std::ceil(size.height * scale)),
           SWP_NOZORDER | SWP_NOACTIVATE);
        if (scale == scale_) {
            return;
        }
    }
}

void WindowElement::update_layout() {
    if (is_panel()) {
        fit_panel();
    }
    layout_scale = scale_;
    Size const all = size();
    reset();
    layout::Element::place({}, all);
    Rect const buttons = options_.title_bar ? Rect{} : Rect{{all.width - kNativeButtons.width, 0}, kNativeButtons};
    if (DragBoxElement::avoid(*this, buttons)) {
        reset();
        layout::Element::place({}, all);
    }
    auto const overlays = OverlayElement::find_all(*this);
    std::vector<wuc::Visual> front;
    for (OverlayElement const *overlay : overlays) {
        if (!overlay->has_popup()) {
            front.push_back(overlay->visual());
        }
    }
    Placer placer(*this);
    placer.place_all(
       *this,
       {},
       nullptr,
       std::move(front));
    // One after the other, because the anchor of a popover can be in the overlay before it.
    for (OverlayElement *overlay : overlays) {
        overlay->update_layout(*this);
        placer.place_all(
           *overlay,
           {},
           overlay);
        bool const is_hidden = std::ranges::any_of(
           std::ranges::find(overlays, overlay),
           overlays.end(),
           [](OverlayElement const *later) {
               return !later->has_popup();
           });
        overlay->place_popup(is_hidden);
        overlay->animate_in_once();
    }
    placer.animate_in();

    buttons_.visual().IsVisible(!options_.title_bar);
    if (!options_.title_bar) {
        buttons_.place(
           buttons,
           scale_,
           IsZoomed(handle_) != FALSE);
    }
}

Size WindowElement::pick_size(layout::Proposal proposal) {
    return {proposal.width.value_or(0), proposal.height.value_or(0)};
}

void WindowElement::place_children(layout::Proposal,
                                   Size size) {
    double top = 0;
    // The menus come last, so that a press on Tab goes to the content first.
    for (layout::Element *child : children()) {
        if (is_menu(*child)) {
            layout::Proposal const offer{size.width, std::nullopt};
            top = child->measure(offer).height;
            child->place({}, offer);
        }
    }
    Size const space{size.width, std::max(0.0, size.height - top)};
    for (layout::Element *child : children()) {
        if (!is_menu(*child)) {
            Point const at = layout::Alignment{}.place(space, child->measure(space));
            child->place({at.x, at.y + top}, space);
        }
    }
}

void WindowElement::show_once() {
    if (std::exchange(shown_, true)) {
        return;
    }
    if (!show_at_last_place()) {
        ShowWindow(handle_, SW_SHOWNORMAL);
    }
    // Windows replaces the first command with the one of the launcher, and "cmake -E env" asks for a hidden window.
    if (IsWindowVisible(handle_) == FALSE) {
        ShowWindow(handle_, SW_SHOWNORMAL);
    }
    SetForegroundWindow(handle_);
    is_placed_ = true;
    if (is_panel()) {
        set_focus(first_tab_stop(*this)); // the arrow keys of a menu need it
    } else if (focused_ == nullptr) {
        std::vector<Visual *> stops;
        collect_stops(*this, stops);
        auto const first = std::ranges::find_if(stops, &Visual::takes_focus_from_click);
        set_focus(first != stops.end() ? *first : nullptr);
    }
}

bool WindowElement::show_at_last_place() const {
    std::istringstream text(options_.place.read ? options_.place.read() : "");
    WINDOWPLACEMENT place{};
    place.length = sizeof place;
    RECT &frame = place.rcNormalPosition;
    bool is_maximized = false;
    if (!(text >> frame.left >> frame.top >> frame.right >> frame.bottom >> is_maximized)) {
        return false;
    }
    place.showCmd = is_maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
    return SetWindowPlacement(handle_, &place) != FALSE; // it also moves the window if its screen is gone
}

void WindowElement::keep_place() const {
    WINDOWPLACEMENT place{};
    place.length = sizeof place;
    if (!is_placed_ || !options_.place.write || IsIconic(handle_) != FALSE || GetWindowPlacement(handle_, &place) == FALSE) {
        return;
    }
    RECT const &frame = place.rcNormalPosition; // of the window before the user made it as large as the screen
    std::ostringstream text;
    text << frame.left << ' ' << frame.top << ' ' << frame.right << ' ' << frame.bottom << ' ' << (place.showCmd == SW_SHOWMAXIMIZED);
    if (text.str() != options_.place.read()) {
        options_.place.write(text.str());
    }
}

void WindowElement::request_close() {
    if (options_.on_close) {
        std::function<void()> const on_close = options_.on_close; // a copy, because the function can replace the original
        on_close();
        return;
    }
    open_ = false;
    ShowWindow(handle_, SW_HIDE);
    update_app();
}

void WindowElement::update_app() {
    if (App *app = App::current(); app != nullptr && shown_) { // before that, the app still builds its first content
        app->update();
    }
}

void WindowElement::apply_theme() {
    BOOL const dark = system_is_dark() ? TRUE : FALSE;
    DwmSetWindowAttribute(
       handle_,
       DWMWA_USE_IMMERSIVE_DARK_MODE,
       &dark,
       sizeof dark);
    root_.Brush(Graphics::get().compositor().CreateColorBrush(native(window_color())));
}

void WindowElement::redraw() {
    apply_theme();
    buttons_.redraw();
    for_each_visual(*this, [](Visual &visual) {
        visual.redraw();
    });
}

Point WindowElement::to_screen(Point at) const {
    POINT point{
        static_cast<LONG>(std::lround(at.x * scale_)),
        static_cast<LONG>(std::lround(at.y * scale_)),
    };
    ClientToScreen(handle_, &point);
    return {static_cast<double>(point.x), static_cast<double>(point.y)};
}

Point WindowElement::from_screen(POINT at) const {
    ScreenToClient(handle_, &at);
    return {at.x / scale_, at.y / scale_};
}

Point WindowElement::point(LPARAM lparam) const {
    return {GET_X_LPARAM(lparam) / scale_, GET_Y_LPARAM(lparam) / scale_};
}

// The pointer.

Visual *WindowElement::hit(Point at) {
    if (OverlayElement *overlay = OverlayElement::front(*this)) {
        Visual *found = find_hit(*overlay, at - overlay->rect().origin);
        return found != nullptr ? found : overlay;
    }
    return find_hit(*this, at);
}

std::vector<Visual *> WindowElement::path(Point at) {
    std::vector<Visual *> result;
    for (Visual *visual = hit(at); visual != nullptr; visual = visual->parent()) {
        result.push_back(visual);
    }
    return result;
}

void WindowElement::pointer_moved(std::optional<Point> at,
                                  WPARAM) {
    pointer_ = at;
    if (at && is_pressed_) {
        if (draggable_ != nullptr && std::hypot(at->x - press_start_.x, at->y - press_start_.y) >= kDragDistance) {
            start_drag(*at); // this window can be gone now
            return;
        }
        if (pressed_ != nullptr) {
            pressed_->drag({.at = local_point(*pressed_, *at)});
        }
        return; // a press keeps the pointer, so nothing else is hovered
    }
    report_hover();
}

void WindowElement::report_hover() {
    if (is_pressed_) {
        return;
    }
    HoverElement::report_all(*this, pointer_);
    ScrollElement::update_bars(*this, pointer_);
    std::string text;
    for (Visual const *visual : pointer_ ? path(*pointer_) : std::vector<Visual *>()) {
        if (text = visual->tooltip(); !text.empty()) {
            break;
        }
    }
    tooltip_->set(handle_, text);
}

void WindowElement::pointer_pressed(Point at,
                                    int clicks,
                                    WPARAM keys) {
    cancel_press();
    tooltip_->set(handle_, "");
    pointer_ = at;
    press_start_ = at;
    is_pressed_ = true;
    SetCapture(handle_);
    auto const visuals = path(at);
    if (auto const taker = std::ranges::find_if(
           visuals,
           &Visual::takes_focus_from_click);
        taker != visuals.end()) {
        set_focus(*taker);
    } else {
        ring_is_on_ = false;
        update_focus_ring();
    }
    for (Visual *visual : visuals) {
        if (auto *draggable = dynamic_cast<DraggableElement *>(visual); draggable != nullptr && draggable->enabled) {
            draggable_ = draggable;
            break;
        }
        if (!visual->lets_drag_out()) {
            break;
        }
    }
    for (Visual *visual : visuals) {
        pressed_ = visual; // before the call, because the press can end at once
        if (visual->press({
                .at = local_point(*visual, at),
                .keys = keys,
                .clicks = clicks,
            })) {
            if (!visual->lets_drag_out() && draggable_ != nullptr && !static_cast<Visual *>(draggable_)->is_inside(*visual)) {
                draggable_ = nullptr; // the scroll bar knows this only after the press. A Draggable inside an OnDrag works
            }
            return;
        }
        pressed_ = nullptr;
    }
}

void WindowElement::pointer_released(Point at,
                                     WPARAM keys) {
    if (!is_pressed_) {
        return;
    }
    pointer_ = at;
    is_pressed_ = false;
    draggable_ = nullptr;
    Visual *visual = std::exchange(pressed_, nullptr);
    ReleaseCapture();
    if (visual != nullptr) {
        visual->release({
            .at = local_point(*visual, at),
            .keys = keys,
        });
    }
    report_hover();
}

void WindowElement::cancel_press() {
    is_pressed_ = false;
    draggable_ = nullptr;
    if (Visual *visual = std::exchange(pressed_, nullptr)) {
        visual->cancel_press();
    }
}

void WindowElement::start_drag(Point at) {
    DraggableElement *draggable = draggable_;
    Point const start = local_point(*draggable, press_start_);
    pointer_ = at;
    cancel_press();
    ReleaseCapture();
    draggable->run_drag({.at = start}); // an update can remove this window during the drag
}

void WindowElement::secondary_pressed(Point at) {
    cancel_press();
    tooltip_->set(handle_, "");
    for (Visual *visual : path(at)) {
        if (visual->secondary_press({.at = local_point(*visual, at)})) {
            return;
        }
    }
}

void WindowElement::wheel_turned(Point at,
                                 Point distance,
                                 bool smooth) {
    for (Visual *visual : path(at)) {
        if (visual->wheel(distance, smooth)) {
            return;
        }
    }
}

bool WindowElement::moves_window(Point at) {
    for (Visual const *visual : path(at)) {
        if (visual->takes_press()) {
            return false;
        }
        if (dynamic_cast<DragBoxElement const *>(visual) != nullptr) {
            return true;
        }
    }
    return at.y < kTopEdge && !DragBoxElement::is_in(*this);
}

void WindowElement::show_cursor() {
    std::optional<CursorShape> shape;
    if (pointer_) {
        for (Visual const *visual : path(*pointer_)) {
            if (shape = visual->cursor(local_point(*visual, *pointer_)); shape) {
                break;
            }
        }
    }
    SetCursor(load_cursor(shape.value_or(CursorShape::Arrow)));
}

// The keyboard.

bool WindowElement::key_pressed(KeyPress const &press,
                                MSG const &message) {
    if (press.key.empty()) {
        return false;
    }
    if (ShortcutElement::perform(press, *this)) {
        return true;
    }
    if (press == KeyPress{.key = kEscapeKey} && OverlayElement::escape(*this)) {
        return true;
    }
    if (press == KeyPress{.key = kEscapeKey} && is_panel()) {
        request_close();
        return true;
    }
    for (Visual *visual = focused_; visual != nullptr; visual = visual->parent()) {
        if (visual->key(press)) {
            return true;
        }
        if (visual->takes_key(press)) {
            visual->text_message(message);
            return true;
        }
    }
    if (press.key == kTabKey && !press.command && !press.option) {
        move_focus(!press.shift);
        return true;
    }
    return change_history(press) || (OverlayElement::front(*this) == nullptr && MenuBarElement::perform(press));
}

bool WindowElement::change_history(KeyPress const &press) const {
    bool const undo = press == KeyPress{.key = "z", .command = true};
    bool const redo = press == KeyPress{.key = "y", .command = true} || press == KeyPress{.key = "z", .command = true, .shift = true};
    if (!undo && !redo) {
        return false;
    }
    OverlayElement const *overlay = OverlayElement::front(*this);
    UndoHistory const *history = overlay != nullptr ? UndoElement::find(*overlay) : UndoElement::find(*this);
    if (history == nullptr) {
        return false;
    }
    UndoHistory const copy = *history; // an update can remove its element
    undo ? copy.undo() : copy.redo();
    return true;
}

void WindowElement::set_focus(Visual *visual,
                              bool from_keyboard) {
    if (visual != nullptr && (!visual->accepts_focus() || OverlayElement::covers(*visual))) {
        return;
    }
    if (visual != focused_) {
        if (Visual *old = std::exchange(focused_, nullptr)) {
            old->focus_changed(false);
        }
        focused_ = visual;
        if (visual != nullptr) {
            visual->focus_changed(true);
            report_focus(*visual);
        }
    }
    ring_is_on_ = from_keyboard;
    if (from_keyboard && visual != nullptr) {
        for (Visual *outer = visual->parent(); outer != nullptr; outer = outer->parent()) {
            if (auto *scroll = dynamic_cast<ScrollElement *>(outer)) {
                scroll->reveal(visual->rect_in_window());
            }
        }
    }
    // An update that replaces the focused element takes its focus away. The update reports the result at its end.
    if (App const *app = App::current(); app != nullptr && !app->is_updating()) {
        FocusElement::report_all();
        ScrollElement::request_items(); // a lazy stack keeps the item with the focus
        update_focus_ring();
    }
}

void WindowElement::move_focus(bool forward) {
    OverlayElement const *overlay = OverlayElement::front(*this);
    std::vector<Visual *> stops;
    collect_stops(
       overlay != nullptr ? static_cast<layout::Element const &>(*overlay) : *this,
       stops);
    if (stops.empty()) {
        return;
    }
    auto const count = static_cast<std::ptrdiff_t>(stops.size());
    auto const found = std::ranges::find(stops, focused_);
    std::ptrdiff_t const at = found != stops.end() ? found - stops.begin() + (forward ? 1 : count - 1) : forward ? 0
                                                                                                                 : count - 1;
    set_focus(stops[static_cast<std::size_t>(at % count)], true);
}

Visual *WindowElement::first_tab_stop(layout::Element const &element) const {
    std::vector<Visual *> stops;
    collect_stops(element, stops);
    return stops.empty() ? nullptr : stops.front();
}

void WindowElement::update_focus_ring() {
    bool const on = focused_ != nullptr && ring_is_on_ && active_ && focused_->shows_focus_ring();
    wuc::ContainerVisual const parent = on ? focused_->visual() : nullptr;
    if (parent != ring_parent_) {
        if (ring_parent_ != nullptr) {
            ring_parent_.Children().Remove(ring_->visual);
        }
        ring_parent_ = parent;
        if (parent != nullptr) {
            if (ring_ == nullptr) {
                ring_ = std::make_unique<FocusRing>();
            }
            parent.Children().InsertAtTop(ring_->visual);
        }
    }
    if (!on) {
        return;
    }
    // The visual cuts its shapes to its size, so it needs space for the line around the element.
    auto const line = static_cast<float>(std::round(2 * scale_));
    float2 const size{
        static_cast<float>(focused_->rect().size.width * scale_) + 2 * line,
        static_cast<float>(focused_->rect().size.height * scale_) + 2 * line,
    };
    ring_->visual.Offset({
        -line,
        -line,
        0,
    });
    ring_->visual.Size(size);
    ring_->visual.Shapes().GetAt(0).as<wuc::CompositionSpriteShape>().StrokeThickness(line);
    ring_->brush.set(accent_color(), nullptr);
    ring_->rect.set(
       {line / 2, line / 2},
       {size.x - line, size.y - line},
       static_cast<float>(7 * scale_),
       nullptr);
}

void WindowElement::release(Visual &visual) {
    if (pressed_ == &visual || static_cast<Visual *>(draggable_) == &visual) {
        cancel_press();
        ReleaseCapture();
    }
    if (focused_ == &visual) {
        set_focus(nullptr);
        update_focus_ring();
    }
    forget(visual);
}

void WindowElement::forget(Visual &visual) {
    if (pressed_ == &visual) {
        pressed_ = nullptr;
    }
    if (static_cast<Visual *>(draggable_) == &visual) {
        draggable_ = nullptr;
    }
    if (focused_ == &visual) {
        focused_ = nullptr;
        if (ring_parent_ != nullptr) {
            ring_parent_.Children().Remove(ring_->visual);
            ring_parent_ = nullptr;
        }
    }
}

// The messages of Windows.

LRESULT CALLBACK WindowElement::handle_message(HWND window,
                                               UINT message,
                                               WPARAM wparam,
                                               LPARAM lparam) noexcept {
    auto *element = reinterpret_cast<WindowElement *>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return element != nullptr ? element->message(message, wparam, lparam) : DefWindowProcW(window, message, wparam, lparam);
}

void WindowElement::track_leave(DWORD flags) {
    if (!std::exchange(tracks_leave_, true)) {
        TRACKMOUSEEVENT track{
            sizeof track,
            TME_LEAVE | flags,
            handle_,
            0,
        };
        TrackMouseEvent(&track);
    }
}

LRESULT WindowElement::hit_frame(LPARAM lparam) {
    LRESULT const native = DefWindowProcW(
       handle_,
       WM_NCHITTEST,
       0,
       lparam);
    if (options_.title_bar || native != HTCLIENT) {
        return native;
    }
    Point const at = from_screen({GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)});
    if (IsZoomed(handle_) == FALSE && at.y < 4) { // Windows does not know the top edge anymore
        double const corner = 12;
        return at.x < corner ? HTTOPLEFT : at.x > size().width - corner ? HTTOPRIGHT
                                                                        : HTTOP;
    }
    if (auto const button = buttons_.hit(at)) {
        return *button;
    }
    return moves_window(at) ? HTCAPTION : HTCLIENT;
}

/// The buttons of a window without a title bar. Returns true if Windows must not handle the message.
bool WindowElement::caption_message(UINT message,
                                    WPARAM wparam,
                                    LPARAM lparam) {
    auto const hit = static_cast<LRESULT>(wparam);
    bool const on_button = !options_.title_bar && (hit == HTMINBUTTON || hit == HTMAXBUTTON || hit == HTCLOSE);
    switch (message) {
    case WM_NCMOUSEMOVE:
        track_leave(TME_NONCLIENT);
        buttons_.set_hovered(on_button ? std::optional(hit) : std::nullopt);
        pointer_moved(on_button || !active_ || options_.title_bar ? std::nullopt : std::optional(from_screen({GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)})));
        return on_button;
    case WM_NCMOUSELEAVE:
        tracks_leave_ = false;
        buttons_.set_hovered(std::nullopt);
        buttons_.pressed.reset();
        pointer_moved(std::nullopt);
        return false;
    case WM_NCLBUTTONDOWN:
    case WM_NCLBUTTONDBLCLK:
        buttons_.pressed = on_button ? std::optional(hit) : std::nullopt;
        return on_button; // or Windows draws its own old buttons
    case WM_NCLBUTTONUP:
        if (on_button && std::exchange(buttons_.pressed, std::nullopt) == hit) {
            WPARAM const command = hit == HTCLOSE ? SC_CLOSE : hit == HTMINBUTTON        ? SC_MINIMIZE
                                                            : IsZoomed(handle_) != FALSE ? SC_RESTORE
                                                                                         : SC_MAXIMIZE;
            PostMessageW(
               handle_,
               WM_SYSCOMMAND,
               command,
               0);
        }
        return on_button;
    default:
        return false;
    }
}

/// The focus of the window comes or goes. The element with the focus keeps it for the next time.
void WindowElement::give_focus_back(bool active) {
    if (focused_ != nullptr) {
        focused_->focus_changed(active);
    }
}

LRESULT WindowElement::text_message(UINT message,
                                    WPARAM wparam,
                                    LPARAM lparam) {
    std::optional<LRESULT> result;
    if (focused_ != nullptr) {
        result = focused_->text_message({
            handle_,
            message,
            wparam,
            lparam,
            0,
            {},
        });
    }
    return result ? *result : DefWindowProcW(handle_, message, wparam, lparam);
}

/// Opens or selects the menus of the MenuBar, for Alt and F10. Returns false if there are none.
bool WindowElement::open_menu() {
    if (OverlayElement::front(*this) != nullptr || App::current()->menus_now().empty()) {
        return false;
    }
    if (!options_.title_bar) {
        open_menu_popup(*this);
        return true;
    }
    for (layout::Element *child : children()) {
        if (is_menu(*child)) {
            set_focus(first_tab_stop(*child), true);
        }
    }
    return true;
}

IDropTarget *WindowElement::drop_target() const {
    return drop_target_.get();
}

std::optional<LRESULT> WindowElement::popup_message(HWND popup,
                                                    UINT message,
                                                    WPARAM wparam,
                                                    LPARAM lparam) {
    switch (message) {
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT track{
            sizeof track,
            TME_LEAVE,
            popup,
            0,
        };
        TrackMouseEvent(&track);
        break;
    }
    case WM_MOUSELEAVE: {
        // This message can come after the first one of the next window.
        POINT at{};
        GetCursorPos(&at);
        if (WindowFromPoint(at) != handle_ && !PopupWindow::is_at_pointer(handle_)) {
            pointer_moved(std::nullopt);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (!active_) { // a popover stays open while the user is in another app, and it cannot get the focus itself
            SetForegroundWindow(handle_);
        }
        break;
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        break;
    case WM_SETCURSOR:
    case WM_MOUSEWHEEL: // its place is on the screen
    case WM_MOUSEHWHEEL:
        return this->message(
           message,
           wparam,
           lparam);
    case WM_GETOBJECT:
        if (static_cast<long>(lparam) == static_cast<long>(UiaRootObjectId)) {
            return UiaReturnRawElementProvider(
               popup,
               wparam,
               lparam,
               popup_provider(popup).get());
        }
        return std::nullopt;
    default:
        return std::nullopt;
    }
    POINT at{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
    MapWindowPoints(
       popup,
       handle_,
       &at,
       1);
    if (message == WM_MOUSEMOVE) {
        if (active_) {
            pointer_moved(Point{at.x / scale_, at.y / scale_}, wparam);
        }
        return 0;
    }
    return this->message(
       message,
       wparam,
       MAKELPARAM(at.x, at.y));
}

LRESULT WindowElement::message(UINT message,
                               WPARAM wparam,
                               LPARAM lparam) {
    switch (message) {
    case WM_NCCALCSIZE:
        if (wparam != FALSE && !options_.title_bar) {
            RECT &rect = reinterpret_cast<NCCALCSIZE_PARAMS *>(lparam)->rgrc[0];
            LONG const top = rect.top;
            DefWindowProcW(
               handle_,
               message,
               wparam,
               lparam);
            rect.top = top;
            if (IsZoomed(handle_) != FALSE) { // Windows puts the frame outside of the screen
                auto const dpi = static_cast<UINT>(std::lround(scale_ * 96));
                rect.top += GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
            }
            return 0;
        }
        break;
    case WM_NCHITTEST:
        return hit_frame(lparam);
    case WM_NCRBUTTONDOWN:
        OverlayElement::close_menus(*this);
        break;
    case WM_MOVE:
        OverlayElement::close_menus(*this);
        if (IsIconic(handle_) == FALSE && OverlayElement::has_popover(*this)) {
            update_app();
        }
        break;
    case WM_NCMOUSEMOVE:
    case WM_NCMOUSELEAVE:
    case WM_NCLBUTTONDOWN:
    case WM_NCLBUTTONDBLCLK:
    case WM_NCLBUTTONUP:
        if (message == WM_NCLBUTTONDOWN) {
            OverlayElement::close_menus(*this);
        }
        if (caption_message(
               message,
               wparam,
               lparam)) {
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        ValidateRect(handle_, nullptr);
        return 0;
    case WM_SIZE:
        if (wparam != SIZE_MINIMIZED) {
            keep_place();
            update_app();
        }
        return 0;
    case WM_EXITSIZEMOVE: // the user released the edge or the title bar
        keep_place();
        return 0;
    case WM_DPICHANGED: {
        scale_ = LOWORD(wparam) / 96.0;
        RECT const &rect = *reinterpret_cast<RECT const *>(lparam);
        SetWindowPos(
           handle_,
           nullptr,
           rect.left,
           rect.top,
           rect.right - rect.left,
           rect.bottom - rect.top,
           SWP_NOZORDER | SWP_NOACTIVATE);
        update_app();
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto &info = *reinterpret_cast<MINMAXINFO *>(lparam);
        SIZE const min = window_size({
            options_.min_width.value_or(0),
            options_.min_height.value_or(0),
        });
        info.ptMinTrackSize = {
            options_.min_width ? min.cx : info.ptMinTrackSize.x,
            options_.min_height ? min.cy : info.ptMinTrackSize.y,
        };
        SIZE const max = window_size({
            options_.max_width.value_or(0),
            options_.max_height.value_or(0),
        });
        info.ptMaxTrackSize = {options_.max_width ? std::max(max.cx, info.ptMinTrackSize.x) : info.ptMaxTrackSize.x,
                               options_.max_height ? std::max(max.cy, info.ptMinTrackSize.y) : info.ptMaxTrackSize.y};
        return 0;
    }
    case WM_SETTINGCHANGE:
    case WM_DWMCOLORIZATIONCOLORCHANGED:
        run_later([] { // the settings of WinRT change a little later
            if (App *app = App::current()) {
                for (WindowElement *window : app->windows()) {
                    window->redraw();
                }
                app->refresh_system();
                app->update();
            }
        });
        break;
    case WM_CLOSE:
        request_close();
        return 0;
    case WM_ACTIVATE:
        active_ = LOWORD(wparam) != WA_INACTIVE;
        if (!active_) {
            cancel_press();
            pointer_moved(std::nullopt);
            OverlayElement::close_menus(*this);
            if (is_panel() && !(icon_->is_pressed && icon_->is_pressed())) { // a click on the icon closes the panel itself
                request_close();
            }
        }
        update_focus_ring();
        break; // it sets the focus of the window
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        give_focus_back(message == WM_SETFOCUS);
        return 0;
    case WM_CAPTURECHANGED:
        if (reinterpret_cast<HWND>(lparam) != handle_) {
            cancel_press();
        }
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lparam) == HTCLIENT) {
            show_cursor();
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE:
        track_leave(0);
        buttons_.set_hovered(std::nullopt);
        if (active_) {
            pointer_moved(point(lparam), wparam);
        }
        return 0;
    case WM_MOUSELEAVE:
        tracks_leave_ = false;
        if (!PopupWindow::is_at_pointer(handle_)) { // the pointer can go from a button to its menu
            pointer_moved(std::nullopt);
        }
        return 0;
    case WM_LBUTTONDOWN: {
        // Windows reports only two clicks, and a text needs three.
        DWORD const time = static_cast<DWORD>(GetMessageTime());
        Point const at = point(lparam);
        bool const again = time - last_click_ <= GetDoubleClickTime() && std::abs(at.x - press_start_.x) <= 2 && std::abs(at.y - press_start_.y) <= 2;
        clicks_ = again ? clicks_ + 1 : 1;
        last_click_ = time;
        pointer_pressed(
           at,
           clicks_,
           wparam);
        return 0;
    }
    case WM_LBUTTONUP:
        pointer_released(point(lparam), wparam);
        return 0;
    case WM_RBUTTONUP:
        secondary_pressed(point(lparam));
        return 0;
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL: {
        int const delta = GET_WHEEL_DELTA_WPARAM(wparam);
        double const distance = kWheelStep * delta / WHEEL_DELTA;
        bool const across = message == WM_MOUSEHWHEEL || (GET_KEYSTATE_WPARAM(wparam) & MK_SHIFT) != 0;
        Point const way = message == WM_MOUSEHWHEEL ? Point{distance, 0} : across ? Point{-distance, 0}
                                                                                  : Point{
                                                                                        0,
                                                                                        -distance,
                                                                                    };
        wheel_turned(
           from_screen({GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)}),
           way,
           delta % WHEEL_DELTA == 0);
        return 0;
    }
    case WM_CONTEXTMENU:
        if (lparam == -1 && focused_ != nullptr) { // the menu key
            Rect const rect = focused_->visible_rect();
            secondary_pressed({
                rect.origin.x + rect.size.width / 2,
                rect.origin.y + rect.size.height / 2,
            });
        }
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: {
        if (wparam == VK_PROCESSKEY) { // an input method uses the key
            return text_message(
               message,
               wparam,
               lparam);
        }
        MSG const event{
            handle_,
            message,
            wparam,
            lparam,
            0,
            {},
        };
        HWND const window = handle_;
        KeyPress const press = key_press(wparam);
        bool const is_text = focused_ != nullptr && focused_->takes_key(press);
        if (key_pressed(press, event)) {
            if (!is_text) { // the character of this key is in the queue already
                MSG character;
                PeekMessageW(
                   &character,
                   window,
                   message == WM_KEYDOWN ? WM_CHAR : WM_SYSCHAR,
                   message == WM_KEYDOWN ? WM_DEADCHAR : WM_SYSDEADCHAR,
                   PM_REMOVE);
            }
            return 0;
        }
        break;
    }
    case WM_SYSCOMMAND:
        if ((wparam & 0xFFF0) == SC_KEYMENU && lparam == 0) { // Alt alone, or F10
            open_menu();
            return 0; // or the next key goes to a system menu that nobody sees
        }
        break;
    case WM_CHAR:
    case WM_KEYUP:
    case WM_DEADCHAR:
    case WM_UNICHAR:
    case WM_IME_STARTCOMPOSITION:
    case WM_IME_COMPOSITION:
    case WM_IME_ENDCOMPOSITION:
    case WM_IME_NOTIFY:
    case WM_IME_REQUEST:
    case WM_IME_CHAR:
    case WM_IME_SETCONTEXT:
    case WM_INPUTLANGCHANGE:
        return text_message(
           message,
           wparam,
           lparam);
    case WM_GETOBJECT:
        if (static_cast<long>(lparam) == static_cast<long>(UiaRootObjectId)) {
            return UiaReturnRawElementProvider(
               handle_,
               wparam,
               lparam,
               window_provider(*this).get());
        }
        break;
    default:
        break;
    }
    return DefWindowProcW(
       handle_,
       message,
       wparam,
       lparam);
}

} // namespace composi::ui
