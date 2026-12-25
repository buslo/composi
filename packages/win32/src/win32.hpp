#pragma once

// The headers of Windows, in the order that they need. It is also the precompiled header, because C++/WinRT is slow to read.
// The macros must be first, because unknwn.h includes windows.h.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX // or std::min and std::max do not compile
#endif
#ifndef UNICODE
#define UNICODE
#endif
#include <unknwn.h>
#include <windows.h>

#include <ole2.h> // WIN32_LEAN_AND_MEAN leaves it out
#include <windowsx.h>

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Effects.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Composition.Desktop.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.UI.h>

#include <d2d1_3.h>
#include <dwrite_3.h>

#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace composi::ui {

namespace wuc = winrt::Windows::UI::Composition;
using winrt::com_ptr;
using winrt::Windows::Foundation::Numerics::float2;
using winrt::Windows::Foundation::Numerics::float3;
using WinColor = winrt::Windows::UI::Color;

/// Makes a value that no destructor ends, because the objects of Windows must not go away after the main function.
/// C++/WinRT does not permit a "new" of its types alone.
template <class T>
T const &forever(T value) {
    struct Holder {
        T value;
    };
    return (new Holder{std::move(value)})->value;
}

/// UTF-16 for a function of Windows. A character that is not UTF-8 becomes "�".
std::wstring wide(std::string_view text);
std::string narrow(std::wstring_view text);

} // namespace composi::ui
