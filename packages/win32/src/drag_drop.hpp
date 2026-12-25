#pragma once

#include "visual.hpp"

#include "composi/layout/node.hpp"
#include "composi/ui/drag_drop.hpp"

#include <any>
#include <functional>
#include <typeinfo>

namespace composi::ui {

/// The value that the user drags from this app. A data object cannot hold a C++ value, so it has only a mark.
class DragSession {
public:
    static void begin(std::any value);
    static void end();
    static bool is_active();
};

/// What another app gets for a value.
com_ptr<IDataObject> drag_data(std::any const &value);

/// The element of Draggable.
class DraggableElement : public layout::WrapperElement, public ContainerPart {
public:
    std::any value;
    bool enabled = true;

    Hits hits() const override {
        return Hits::All;
    }
    bool takes_press() const override {
        return true;
    }

    /// Returns after the user ends the drag. This element can be gone then.
    void run_drag(Pointer const &pointer);
};

/// The element of DropTarget.
class DropElement : public layout::WrapperElement, public ContainerPart {
public:
    ~DropElement() override;

    std::type_info const *type = nullptr;
    std::function<void(std::any const &)> action;
    std::function<void(bool)> over;
    bool enabled = true;

    Hits hits() const override {
        return Hits::All;
    }

    // These functions look for the nearest target around `visual` that accepts the value.
    // An input gives `keeps_text`, and then no target gets a text.

    /// Writes `over` of the target, and returns what the drop does.
    static DWORD enter(Visual *visual,
                       IDataObject &data,
                       bool keeps_text = false);
    static void leave();
    static bool drop(Visual *visual,
                     IDataObject &data,
                     bool keeps_text = false);
};

/// Gets each drag over a window, and gives it to the element below the pointer.
class WindowDropTarget : public winrt::implements<WindowDropTarget, IDropTarget> {
public:
    explicit WindowDropTarget(WindowElement &window);

    /// The window goes away.
    void disconnect() {
        window_ = nullptr;
    }

    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject *data,
                                        DWORD keys,
                                        POINTL at,
                                        DWORD *effect) noexcept override;
    HRESULT STDMETHODCALLTYPE DragOver(DWORD keys,
                                       POINTL at,
                                       DWORD *effect) noexcept override;
    HRESULT STDMETHODCALLTYPE DragLeave() noexcept override;
    HRESULT STDMETHODCALLTYPE Drop(IDataObject *data,
                                   DWORD keys,
                                   POINTL at,
                                   DWORD *effect) noexcept override;

private:
    Visual *hit(POINTL at) const;
    DWORD move(DWORD keys,
               POINTL at,
               DWORD allowed);
    void set_input(com_ptr<IDropTarget> const &input,
                   DWORD keys,
                   POINTL at,
                   DWORD *effect);

    WindowElement *window_;
    com_ptr<IDataObject> data_;
    com_ptr<IDropTarget> input_; // the text input below the pointer, if it gets the text
};

} // namespace composi::ui
