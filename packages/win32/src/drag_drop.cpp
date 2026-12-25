#include "drag_drop.hpp"

#include "clipboard.hpp"
#include "text_input.hpp"
#include "window.hpp"

#include "composi/ui/platform/locals.hpp"

#include <shlobj_core.h>

#include <algorithm>
#include <any>
#include <cmath>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <typeinfo>
#include <utility>

namespace composi::ui {
namespace {

/// The mark for a value that stays in this app.
CLIPFORMAT value_format() {
    static auto const format = static_cast<CLIPFORMAT>(RegisterClipboardFormatW(L"dev.composi.value"));
    return format;
}

FORMATETC memory_format(CLIPFORMAT format) {
    return {
        format,
        nullptr,
        DVASPECT_CONTENT,
        -1,
        TYMED_HGLOBAL,
    };
}

void put(IDataObject &data,
         CLIPFORMAT format,
         HGLOBAL memory) {
    FORMATETC how = memory_format(format);
    STGMEDIUM medium{
        .tymed = TYMED_HGLOBAL,
        .hGlobal = memory,
        .pUnkForRelease = nullptr,
    };
    if (FAILED(data.SetData(
           &how,
           &medium,
           TRUE))) {
        ReleaseStgMedium(&medium);
    }
}

/// Runs `read` with the memory of a format, if `data` has it.
void with_memory(IDataObject &data,
                 CLIPFORMAT format,
                 std::function<void(HGLOBAL)> const &read) {
    FORMATETC how = memory_format(format);
    STGMEDIUM medium{};
    if (data.GetData(&how, &medium) == S_OK) {
        read(medium.hGlobal);
        ReleaseStgMedium(&medium);
    }
}

std::any &dragged() {
    static std::any value;
    return value;
}

/// The value of a drag as `type`, or nothing. Another app can only give files or a text.
std::any value_of(IDataObject &data,
                  std::type_info const &type) {
    if (DragSession::is_active()) {
        return dragged().type() == type ? dragged() : std::any{};
    }
    if (type != typeid(Files) && type != typeid(std::string)) {
        return {};
    }
    Files files;
    with_memory(
       data,
       CF_HDROP,
       [&](HGLOBAL memory) {
           files.paths = read_files(memory);
       });
    if (type == typeid(Files)) {
        return files.paths.empty() ? std::any{} : std::any(std::move(files));
    }
    std::any text;
    if (files.paths.empty()) {
        with_memory(
           data,
           CF_UNICODETEXT,
           [&](HGLOBAL memory) {
               text = read_text(memory);
           });
    }
    return text;
}

struct Target {
    DropElement *element = nullptr;
    std::any value;
};

Target find_target(Visual *visual,
                   IDataObject &data,
                   bool keeps_text) {
    for (; visual != nullptr; visual = visual->parent()) {
        auto *element = dynamic_cast<DropElement *>(visual);
        if (element == nullptr || !element->enabled || (keeps_text && *element->type == typeid(std::string))) {
            continue;
        }
        if (std::any value = value_of(data, *element->type); value.has_value()) {
            return {element, std::move(value)};
        }
    }
    return {};
}

/// The target below the pointer. Its function stays valid after the element is gone, so that no State stays true.
struct Entered {
    DropElement const *element = nullptr;
    std::function<void(bool)> over;
};
Entered &entered() {
    static Entered current;
    return current;
}

void set_entered(DropElement const *element) {
    if (entered().element == element) {
        return;
    }
    Entered const old = std::exchange(
       entered(),
       element != nullptr ? Entered{element, element->over} : Entered{});
    if (old.over) {
        old.over(false);
    }
    if (element != nullptr && element->over) {
        element->over(true);
    }
}

class DropSource : public winrt::implements<DropSource, IDropSource> {
public:
    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape,
                                                DWORD keys) noexcept override {
        if (escape != FALSE || (keys & MK_RBUTTON) != 0) {
            return DRAGDROP_S_CANCEL;
        }
        return (keys & MK_LBUTTON) == 0 ? DRAGDROP_S_DROP : S_OK;
    }
    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) noexcept override {
        return DRAGDROP_S_USEDEFAULTCURSORS;
    }
};

/// Shows a copy of the element below the pointer during the drag. The screen has its pixels already.
void add_picture(IDataObject &data,
                 Visual const &visual,
                 Pointer const &pointer) {
    Rect const rect = visual.visible_rect();
    Point const from = visual.window()->to_screen(rect.origin);
    SIZE const size{
        static_cast<LONG>(std::lround(rect.size.width * visual.scale())),
        static_cast<LONG>(std::lround(rect.size.height * visual.scale())),
    };
    auto const helper = winrt::try_create_instance<IDragSourceHelper>(CLSID_DragDropHelper);
    if (size.cx <= 0 || size.cy <= 0 || helper == nullptr || IsWindowVisible(visual.window()->handle()) == FALSE) {
        return;
    }
    HDC const screen = GetDC(nullptr);
    HDC const memory = CreateCompatibleDC(screen);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = size.cx;
    info.bmiHeader.biHeight = -size.cy; // from the top
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void *bits = nullptr;
    HBITMAP const bitmap = CreateDIBSection(
       screen,
       &info,
       DIB_RGB_COLORS,
       &bits,
       nullptr,
       0);
    if (bitmap != nullptr) {
        HGDIOBJ const old = SelectObject(memory, bitmap);
        BitBlt(
           memory,
           0,
           0,
           size.cx,
           size.cy,
           screen,
           static_cast<int>(from.x),
           static_cast<int>(from.y),
           SRCCOPY);
        GdiFlush();
        SelectObject(memory, old);
        auto *pixels = static_cast<DWORD *>(bits);
        std::for_each(
           pixels,
           pixels + static_cast<std::ptrdiff_t>(size.cx) * size.cy,
           [](DWORD &pixel) {
               pixel |= 0xFF000000;
           }); // the screen has no alpha
        Point const hidden = rect.origin - visual.rect_in_window().origin;
        SHDRAGIMAGE image{
            size,
            {
                static_cast<LONG>(std::lround((pointer.at.x - hidden.x) * visual.scale())),
                static_cast<LONG>(std::lround((pointer.at.y - hidden.y) * visual.scale())),
            },
            bitmap,
            CLR_NONE,
        };
        if (FAILED(helper->InitializeFromBitmap(&image, &data))) {
            DeleteObject(bitmap); // or the helper owns it
        }
    }
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
}

/// The system draws the picture of the drag only if the target asks for it.
IDropTargetHelper *picture_helper() {
    static com_ptr<IDropTargetHelper> const helper = winrt::try_create_instance<IDropTargetHelper>(CLSID_DragDropHelper);
    return helper.get();
}

/// Text and files that go to another app are a copy, and a move inside this app is only a mark for the pointer.
DWORD effect_of_drop(DWORD allowed) {
    DWORD const wanted = DragSession::is_active() ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
    return (allowed & wanted) != 0 ? wanted : allowed & (DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK);
}

} // namespace

void DragSession::begin(std::any value) {
    dragged() = std::move(value);
}
void DragSession::end() {
    dragged().reset();
    DropElement::leave();
}
bool DragSession::is_active() {
    return dragged().has_value();
}

com_ptr<IDataObject> drag_data(std::any const &value) {
    com_ptr<IDataObject> data;
    winrt::check_hresult(SHCreateDataObject(
       nullptr,
       0,
       nullptr,
       nullptr,
       winrt::guid_of<IDataObject>(),
       data.put_void()));
    if (auto const *files = std::any_cast<Files>(&value)) {
        put(
           *data,
           CF_HDROP,
           make_files(files->paths));
    } else if (auto const *text = std::any_cast<std::string>(&value)) {
        put(
           *data,
           CF_UNICODETEXT,
           make_text(*text));
    } else {
        put(
           *data,
           value_format(),
           GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 1));
    }
    return data;
}

void DraggableElement::run_drag(Pointer const &pointer) {
    if (auto const *files = std::any_cast<Files>(&value); files != nullptr && files->paths.empty()) {
        return;
    }
    com_ptr<IDataObject> const data = drag_data(value);
    add_picture(
       *data,
       *this,
       pointer);
    // Only this app knows the mark. Another app gets a copy, because a move would delete the files.
    bool const is_ours = value.type() != typeid(Files) && value.type() != typeid(std::string);
    DragSession::begin(value);
    DWORD effect = DROPEFFECT_NONE;
    DoDragDrop(
       data.get(),
       winrt::make<DropSource>().get(),
       is_ours ? DROPEFFECT_MOVE : DROPEFFECT_COPY,
       &effect);
    DragSession::end();
}

DropElement::~DropElement() {
    if (entered().element == this) {
        entered().element = nullptr; // leave() still writes the State
    }
}

DWORD DropElement::enter(Visual *visual,
                         IDataObject &data,
                         bool keeps_text) {
    Target const target = find_target(
       visual,
       data,
       keeps_text);
    set_entered(target.element);
    return target.element == nullptr ? DROPEFFECT_NONE : DragSession::is_active() ? DROPEFFECT_MOVE
                                                                                  : DROPEFFECT_COPY;
}

void DropElement::leave() {
    Entered const old = std::exchange(entered(), {});
    if (old.over) {
        old.over(false);
    }
}

bool DropElement::drop(Visual *visual,
                       IDataObject &data,
                       bool keeps_text) {
    Target const target = find_target(
       visual,
       data,
       keeps_text);
    leave();
    if (target.element == nullptr) {
        return false;
    }
    auto const run = target.element->action; // a copy, because the action can replace the original
    run(target.value);
    return true;
}

WindowDropTarget::WindowDropTarget(WindowElement &window)
    : window_(&window) {}

Visual *WindowDropTarget::hit(POINTL at) const {
    return window_ != nullptr ? window_->hit(window_->from_screen({at.x, at.y})) : nullptr;
}

void WindowDropTarget::set_input(com_ptr<IDropTarget> const &input,
                                 DWORD keys,
                                 POINTL at,
                                 DWORD *effect) {
    if (input == input_) {
        if (input_ != nullptr) {
            input_->DragOver(
               keys,
               at,
               effect);
        }
        return;
    }
    if (input_ != nullptr) {
        input_->DragLeave();
    }
    input_ = input;
    if (input_ != nullptr) {
        input_->DragEnter(
           data_.get(),
           keys,
           at,
           effect);
    }
}

DWORD WindowDropTarget::move(DWORD keys,
                             POINTL at,
                             DWORD allowed) {
    Visual *visual = hit(at);
    auto *box = dynamic_cast<TextBoxElement *>(visual);
    com_ptr<IDropTarget> input = box != nullptr ? box->drop_target() : nullptr;
    if (DropElement::enter(visual, *data_, input != nullptr) != DROPEFFECT_NONE) {
        set_input(
           nullptr,
           keys,
           at,
           nullptr);
        return effect_of_drop(allowed);
    }
    DWORD effect = allowed;
    set_input(
       input,
       keys,
       at,
       &effect);
    return input != nullptr ? effect : DROPEFFECT_NONE;
}

HRESULT WindowDropTarget::DragEnter(IDataObject *data,
                                    DWORD keys,
                                    POINTL at,
                                    DWORD *effect) noexcept {
    data_.copy_from(data);
    *effect = move(
       keys,
       at,
       *effect);
    if (IDropTargetHelper *helper = picture_helper(); helper != nullptr && window_ != nullptr) {
        POINT point{at.x, at.y};
        helper->DragEnter(
           window_->handle(),
           data,
           &point,
           *effect);
    }
    return S_OK;
}

HRESULT WindowDropTarget::DragOver(DWORD keys,
                                   POINTL at,
                                   DWORD *effect) noexcept {
    *effect = data_ != nullptr ? move(keys, at, *effect) : DROPEFFECT_NONE;
    if (IDropTargetHelper *helper = picture_helper()) {
        POINT point{at.x, at.y};
        helper->DragOver(&point, *effect);
    }
    return S_OK;
}

HRESULT WindowDropTarget::DragLeave() noexcept {
    DropElement::leave();
    set_input(
       nullptr,
       0,
       {},
       nullptr);
    data_ = nullptr;
    if (IDropTargetHelper *helper = picture_helper()) {
        helper->DragLeave();
    }
    return S_OK;
}

HRESULT WindowDropTarget::Drop(IDataObject *data,
                               DWORD keys,
                               POINTL at,
                               DWORD *effect) noexcept {
    com_ptr<IDropTarget> const keep = get_strong(); // an action can close the window
    data_.copy_from(data);
    DWORD const allowed = *effect;
    *effect = move(
       keys,
       at,
       allowed);
    if (IDropTargetHelper *helper = picture_helper()) {
        POINT point{at.x, at.y};
        helper->Drop(
           data,
           &point,
           *effect);
    }
    if (com_ptr<IDropTarget> const input = std::exchange(input_, nullptr)) {
        *effect = allowed;
        input->Drop(
           data,
           keys,
           at,
           effect);
    } else if (!DropElement::drop(
                  hit(at),
                  *data,
                  dynamic_cast<TextBoxElement *>(hit(at)) != nullptr)) {
        *effect = DROPEFFECT_NONE;
    }
    data_ = nullptr;
    return S_OK;
}

namespace {

struct DraggableNode : layout::WrapperNode {
    std::any value;
    DraggableNode(NodePtr node,
                  std::any v)
        : WrapperNode(std::move(node)),
          value(std::move(v)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<DraggableElement>();
    }
    void update(layout::Element &element) const override {
        auto &draggable = static_cast<DraggableElement &>(element);
        draggable.value = value;
        draggable.enabled = !is_disabled.current();
    }
};

struct DropNode : layout::WrapperNode {
    std::type_info const *type;
    std::function<void(std::any const &)> action;
    std::function<void(bool)> over;
    DropNode(NodePtr node,
             std::type_info const &t,
             std::function<void(std::any const &)> a,
             std::function<void(bool)> o)
        : WrapperNode(std::move(node)),
          type(&t),
          action(std::move(a)),
          over(std::move(o)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<DropElement>();
    }
    void update(layout::Element &element) const override {
        auto &target = static_cast<DropElement &>(element);
        target.type = type;
        target.action = action;
        target.over = over;
        target.enabled = !is_disabled.current();
    }
};

} // namespace

Chain operator|(Chain chain,
                Draggable draggable) {
    return Chain{std::make_shared<DraggableNode>(
       std::move(chain).release(),
       std::move(draggable.value))};
}

Chain detail::drop_target(Chain chain,
                          std::type_info const &type,
                          std::function<void(std::any const &)> action,
                          std::function<void(bool)> over) {
    return Chain{std::make_shared<DropNode>(
       std::move(chain).release(),
       type,
       std::move(action),
       std::move(over))};
}

} // namespace composi::ui
