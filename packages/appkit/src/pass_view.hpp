#pragma once

#include "composi/layout/geometry.hpp"

#import <AppKit/AppKit.h>

#include <functional>

/// A view around the content of a modifier.
@interface ComposiPassView : NSView
@property(nonatomic) BOOL catches;               // NO: a click on a part without a view goes to the view behind
@property(nonatomic, strong) NSCursor *pointer; // nil for the pointer of the view behind
@property(nonatomic) std::function<void(composi::layout::Point)> secondaryClick;

/// The pointer of the nearest Cursor around `view`, or nil.
+ (NSCursor *)pointerAround:(NSView *)view;
@end
