/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include "KeyboardWindowControls.h"
#import <AppKit/AppKit.h>
#include <QWidget>

bool keyboard_window_controls_match(QWidget& widget, bool hidden)
{
    auto* view = reinterpret_cast<NSView*>(widget.internalWinId());
    if (!view.window) {
        NSLog(@"Missing native test window");
        return false;
    }
    for (auto type : { NSWindowCloseButton, NSWindowMiniaturizeButton, NSWindowZoomButton }) {
        auto* button = [view.window standardWindowButton:type];
        if (!button || button.isHidden != hidden) {
            NSLog(@"Control %ld present %d hidden %d expected %d", (long)type, button != nil, button.isHidden, hidden);
            return false;
        }
    }
    return true;
}

bool keyboard_glass_matches(QWidget& widget, bool requested)
{
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 260000
    if (@available(macOS 26.0, *)) {
        auto* surface = reinterpret_cast<NSView*>(widget.internalWinId());
        auto* siblings = surface.superview.subviews;
        auto index = [siblings indexOfObject:surface];
        bool found = false;
        if (index != NSNotFound && index > 0) {
            NSView* backdrop = [siblings objectAtIndex:index - 1];
            for (NSView* child in backdrop.subviews) {
                if ([child isKindOfClass:[NSGlassEffectView class]] && !child.hidden && !backdrop.hidden
                    && NSEqualSizes(child.frame.size, surface.frame.size))
                    found = true;
            }
        }
        return found == (requested && !NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceTransparency
            && !NSWorkspace.sharedWorkspace.accessibilityDisplayShouldIncreaseContrast);
    }
#else
    (void)widget;
    (void)requested;
#endif
    return true;
}
