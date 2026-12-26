#include "notification.hpp"

#include "text.hpp"

#include "composi/ui/platform/notification.hpp"

#import <AppKit/AppKit.h>
#import <UserNotifications/UserNotifications.h>

#include <cstddef>
#include <optional>
#include <string>

static NSString *const kButtonPrefix = @"button-";
static NSString *const kLink = @"link";

/// The center calls it on a thread of its own.
@interface ComposiNotificationDelegate : NSObject <UNUserNotificationCenterDelegate>
@end

@implementation ComposiNotificationDelegate

/// Without this, macOS shows nothing while the app is in front.
- (void)userNotificationCenter:(UNUserNotificationCenter *)__unused center
       willPresentNotification:(UNNotification *)__unused notification
         withCompletionHandler:(void (^)(UNNotificationPresentationOptions))done {
    done(UNNotificationPresentationOptionBanner | UNNotificationPresentationOptionList | UNNotificationPresentationOptionSound);
}

- (void)userNotificationCenter:(UNUserNotificationCenter *)__unused center
   didReceiveNotificationResponse:(UNNotificationResponse *)response
            withCompletionHandler:(void (^)())done {
    std::string const key = response.notification.request.identifier.UTF8String;
    NSString *action = response.actionIdentifier;
    NSString *saved = response.notification.request.content.userInfo[kLink];
    std::string const link = saved != nil ? saved.UTF8String : "";
    std::optional<std::size_t> button;
    if ([action hasPrefix:kButtonPrefix]) {
        button = static_cast<std::size_t>([action substringFromIndex:kButtonPrefix.length].integerValue);
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        composi::ui::notification_clicked(
           key,
           button,
           link);
        done();
    });
}

@end

namespace composi::ui {
namespace {

/// Nil for a program without a bundle, because the system then throws an exception.
UNUserNotificationCenter *center() {
    return NSBundle.mainBundle.bundleIdentifier != nil && [NSBundle.mainBundle.bundlePath.pathExtension isEqualToString:@"app"] ? UNUserNotificationCenter.currentNotificationCenter : nil;
}

/// The system knows the buttons only as a category, so each set of labels gets one.
NSString *category_for(Notification const &notification) {
    static NSMutableDictionary<NSString *, UNNotificationCategory *> *const all = [NSMutableDictionary dictionary];
    if (notification.buttons.empty()) {
        return @"";
    }
    NSMutableArray<NSString *> *labels = [NSMutableArray array];
    NSMutableArray<UNNotificationAction *> *actions = [NSMutableArray array];
    for (NotificationButton const &button : notification.buttons) {
        NSString *name = [NSString stringWithFormat:@"%@%lu", kButtonPrefix, static_cast<unsigned long>(labels.count)];
        NSString *label = native_string(button.label);
        [labels addObject:label];
        [actions addObject:[UNNotificationAction actionWithIdentifier:name title:label options:UNNotificationActionOptionNone]];
    }
    NSString *name = [labels componentsJoinedByString:@"\n"];
    if (all[name] == nil) {
        all[name] = [UNNotificationCategory categoryWithIdentifier:name actions:actions intentIdentifiers:@[] options:UNNotificationCategoryOptionNone];
        [center() setNotificationCategories:[NSSet setWithArray:all.allValues]];
    }
    return name;
}

} // namespace

void start_notifications() {
    static ComposiNotificationDelegate *const delegate = [[ComposiNotificationDelegate alloc] init]; // the center does not keep it
    center().delegate = delegate;
}

void post_notification(Notification const &notification) {
    UNUserNotificationCenter *target = center();
    if (target == nil) {
        NSLog(@"composi: a notification needs an app of composi_add_app()");
        return;
    }
    UNMutableNotificationContent *content = [[UNMutableNotificationContent alloc] init];
    content.title = native_string(notification.title);
    content.body = native_string(notification.text);
    content.sound = notification.sound ? UNNotificationSound.defaultSound : nil;
    content.categoryIdentifier = category_for(notification);
    if (!notification.link.empty()) {
        content.userInfo = @{kLink : native_string(notification.link)};
    }
    UNNotificationRequest *request = [UNNotificationRequest requestWithIdentifier:native_string(notification.key) content:content trigger:nil];
    // The system asks the user only the first time.
    [target requestAuthorizationWithOptions:UNAuthorizationOptionAlert | UNAuthorizationOptionSound
                          completionHandler:^(BOOL granted, NSError *problem) {
                              if (granted) {
                                  [target addNotificationRequest:request withCompletionHandler:nil];
                              } else if (problem != nil) {
                                  NSLog(
                                     @"composi: no notification: %@",
                                     problem.localizedDescription);
                              }
                          }];
}

void withdraw_notification(std::string const &key) {
    [center() removeDeliveredNotificationsWithIdentifiers:@[ native_string(key) ]];
}

} // namespace composi::ui
