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
