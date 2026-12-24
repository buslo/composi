#pragma once

#include "compose/layout/geometry.hpp"

#import <AppKit/AppKit.h>

#include <functional>

/// A view around the content of a modifier.
@interface ComposePassView : NSView
@property(nonatomic) BOOL catches;               // NO: a click on a part without a view goes to the view behind
@property(nonatomic, strong) NSCursor *pointer; // nil for the pointer of the view behind
@property(nonatomic) std::function<void(compose::layout::Point)> secondaryClick;
@end
