#include "notification.hpp"

#include "app_info.hpp"
#include "loop.hpp"
#include "win32.hpp"

#include "composi/ui/platform/notification.hpp"

#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.UI.Notifications.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace composi::ui {
namespace {

namespace dom = winrt::Windows::Data::Xml::Dom;
namespace wun = winrt::Windows::UI::Notifications;

constexpr wchar_t const *kGroup = L"composi"; // Windows can remove one notification only with a group
constexpr std::wstring_view kButtonPrefix = L"button-";

/// The notifications on the screen. Without a reference, Windows does not report their clicks.
std::unordered_map<std::string, wun::ToastNotification> &toasts() {
    static auto &all = *new std::unordered_map<std::string, wun::ToastNotification>; // no destructor after the main function
    return all;
}

/// Windows permits only 64 characters, and a key can be longer.
winrt::hstring tag_of(std::string const &key) {
    return winrt::to_hstring(static_cast<std::uint64_t>(std::hash<std::string>{}(key)));
}

/// Windows shows a notification only for an ID that the registry has. An installer can also do this with a shortcut.
void write_registry() {
    static bool is_written = false;
    if (std::exchange(is_written, true)) {
        return;
    }
    AppInfo const &info = app_info();
    std::wstring const path = L"Software\\Classes\\AppUserModelId\\" + info.id;
    auto const write = [&](wchar_t const *name, std::wstring const &value) {
        RegSetKeyValueW(
           HKEY_CURRENT_USER,
           path.c_str(),
           name,
           REG_SZ,
           value.c_str(),
           static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    };
    write(L"DisplayName", info.name);
    if (!info.icon.empty()) {
        write(L"IconUri", info.icon);
    }
}

/// The DOM replaces the special characters in the texts.
dom::XmlDocument content_of(Notification const &notification) {
    dom::XmlDocument document;
    document.LoadXml(L"<toast><visual><binding template=\"ToastGeneric\"/></visual><actions/></toast>");
    auto const binding = document.SelectSingleNode(L"/toast/visual/binding");
    for (std::string const *line : {&notification.title, &notification.text}) {
        if (!line->empty()) {
            auto const text = document.CreateElement(L"text");
            text.InnerText(wide(*line));
            binding.AppendChild(text);
        }
    }
    auto const actions = document.SelectSingleNode(L"/toast/actions");
    for (std::size_t i = 0; i < notification.buttons.size(); ++i) {
        auto const action = document.CreateElement(L"action");
        action.SetAttribute(L"content", wide(notification.buttons[i].label));
        action.SetAttribute(L"arguments", std::wstring(kButtonPrefix) + std::to_wstring(i));
        actions.AppendChild(action);
    }
    if (!notification.sound) {
        auto const audio = document.CreateElement(L"audio");
        audio.SetAttribute(L"silent", L"true");
        document.DocumentElement().AppendChild(audio);
    }
    return document;
}

std::optional<std::size_t> button_of(std::wstring_view arguments) {
    if (!arguments.starts_with(kButtonPrefix)) {
        return std::nullopt; // a click on the message itself
    }
    return std::stoul(std::wstring(arguments.substr(kButtonPrefix.size())));
}

} // namespace

void post_notification(Notification const &notification) {
    AppInfo const &info = app_info();
    if (info.id.empty()) {
        std::fputs("composi: a notification needs an app of composi_add_app()\n", stderr);
        return;
    }
    write_registry();
    try {
        wun::ToastNotification const toast(content_of(notification));
        toast.Tag(tag_of(notification.key));
        toast.Group(kGroup);
        // Windows calls it on a thread of its own.
        toast.Activated([key = notification.key](wun::ToastNotification const &,
                                                 winrt::Windows::Foundation::IInspectable const &event) {
            auto const button = button_of(event.as<wun::ToastActivatedEventArgs>().Arguments());
            run_later([=] {
                toasts().erase(key);
                notification_clicked(key, button);
            });
        });
        wun::ToastNotificationManager::CreateToastNotifier(info.id).Show(toast);
        toasts().insert_or_assign(notification.key, toast);
    } catch (winrt::hresult_error const &problem) {
        std::fprintf(
           stderr,
           "composi: no notification: %s\n",
           narrow(problem.message()).c_str());
    }
}

void withdraw_notification(std::string const &key) {
    if (toasts().erase(key) == 0) {
        return;
    }
    try {
        wun::ToastNotificationManager::History().Remove(
           tag_of(key),
           kGroup,
           app_info().id);
    } catch (winrt::hresult_error const &) { // the user removed it already
    }
}

void clear_notifications() {
    if (toasts().empty()) {
        return;
    }
    toasts().clear();
    try {
        wun::ToastNotificationManager::History().Clear(app_info().id);
    } catch (winrt::hresult_error const &) { // nothing is there
    }
}

} // namespace composi::ui
