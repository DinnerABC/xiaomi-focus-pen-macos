// SPDX-License-Identifier: GPL-2.0-only
// All callbacks and settings changes run on the main run loop.
#import <IOKit/hid/IOHIDManager.h>
#import <CoreGraphics/CoreGraphics.h>
#include "../include/PenReports.h"

static struct {
    uint64_t until;
    unsigned samples, lightest, peak, pressed, released, posted, relative, moves, taps, holds;
} penTest;

static struct {
    IOHIDManagerRef manager;
    IOHIDDeviceRef source;
    unsigned options, pressure, maximum, buttons, held[3];
    uint64_t sampled, reports;
    BOOL localKeys, localPressure, opened, denied;
    BOOL dualFocus, focusPending, airActive, nativeMotion, motionProbed;
    uint64_t focusStart, firstDelta, wheelNext;
    int dx, dy;
    CGPoint anchor;
    CGPoint origin;
    double remainder;
} penInput;
#include "PenKeyMap.h"

static CGPoint penCursor(void) {
    CGEventRef event = CGEventCreate(NULL);
    if (!event) return CGPointZero;
    CGPoint point = CGEventGetLocation(event);
    CFRelease(event);
    return point;
}

static void penPost(CGEventRef event) {
    if (!event) return;
    CGEventPost(kCGHIDEventTap, event);
    if (penTest.until) ++penTest.posted;
    CFRelease(event);
}

static void penShortcut(unsigned mode) {
    static const CGKeyCode codes[] = {21,6,6,8,9,49,14,11}; // 4 Z Z C V Space E B
    CGKeyCode code;
    CGEventFlags flags = 0;
    if (mode >= PEN_KEY_SCREENSHOT && mode <= PEN_KEY_BRUSH) {
        code = codes[mode - PEN_KEY_SCREENSHOT];
        if (mode <= PEN_KEY_SPOTLIGHT) flags = kCGEventFlagMaskCommand;
        if (mode == PEN_KEY_SCREENSHOT || mode == PEN_KEY_REDO) flags |= kCGEventFlagMaskShift;
    } else return;
    for (int down = 1; down >= 0; --down) {
        CGEventRef event = CGEventCreateKeyboardEvent(NULL, code, down);
        if (event) CGEventSetFlags(event, flags);
        penPost(event);
    }
}

static BOOL penHolding(unsigned mode) {
    for (unsigned i = 0; i < 3; ++i)
        if (penInput.held[i] == mode + 1) return YES;
    return NO;
}

#define PEN_WHEEL_LINES      3
#define PEN_WHEEL_DELAY_MS   260u
#define PEN_WHEEL_REPEAT_MS  80u

static void penWheelStep(unsigned mode) {
    if (mode != PEN_KEY_SCROLL_UP && mode != PEN_KEY_SCROLL_DOWN) return;
    int32_t lines = mode == PEN_KEY_SCROLL_UP ? PEN_WHEEL_LINES : -PEN_WHEEL_LINES;
    if (penInput.options & 32768u) lines = -lines;
    penPost(CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitLine, 1, lines));
}

static void penWheelTick(uint64_t now) {
    BOOL up = penHolding(PEN_KEY_SCROLL_UP);
    BOOL down = penHolding(PEN_KEY_SCROLL_DOWN);
    if (up == down) { penInput.wheelNext = 0; return; }
    if (!penInput.wheelNext || now < penInput.wheelNext) return;
    if (!CGPreflightPostEventAccess()) { penInput.denied = YES; penInput.wheelNext = 0; return; }
    penWheelStep(up ? PEN_KEY_SCROLL_UP : PEN_KEY_SCROLL_DOWN);
    penInput.wheelNext = now + PEN_WHEEL_REPEAT_MS;
}

// This mode is local to the app. Never send its menu index to a V3 kernel.
static void penCancelFocus(void) {
    penInput.focusPending = penInput.airActive = penInput.nativeMotion = penInput.motionProbed = NO;
    penInput.firstDelta = 0;
    penInput.dx = penInput.dy = 0;
}

static void penFocusTick(uint64_t now) {
    if (!penInput.focusPending || now - penInput.focusStart < PEN_FOCUS_HOLD_MS) return;
    if (!penInput.airActive) {
        penInput.airActive = YES;
        penInput.motionProbed = NO;
        penInput.anchor = penCursor();
        if (penTest.until) ++penTest.holds;
    }
    if (!penInput.dx && !penInput.dy) return;
    if (!penInput.motionProbed) {
        if (!penInput.firstDelta || now - penInput.firstDelta < 35) return;
        CGPoint point = penCursor();
        // A native HID mouse service may already have moved the pointer. In that
        // case leave the rest of this hold to macOS instead of doubling the delta.
        if (!CGPointEqualToPoint(point, penInput.anchor)) penInput.nativeMotion = YES;
        penInput.motionProbed = YES;
    }
    if (!penInput.nativeMotion) {
        CGPoint point = penCursor();
        point.x += penInput.dx;
        point.y += penInput.dy;
        CGEventRef move = CGEventCreateMouseEvent(NULL, kCGEventMouseMoved, point, kCGMouseButtonLeft);
        if (move) {
            CGEventSetIntegerValueField(move, kCGMouseEventDeltaX, penInput.dx);
            CGEventSetIntegerValueField(move, kCGMouseEventDeltaY, penInput.dy);
            penPost(move);
            if (penTest.until) ++penTest.moves;
        }
        penInput.anchor = point;
    }
    penInput.dx = penInput.dy = 0;
}

static void penFocusRelease(uint64_t now) {
    BOOL tap = penInput.focusPending && !penInput.airActive &&
               now - penInput.focusStart < PEN_FOCUS_HOLD_MS;
    penCancelFocus();
    if (!tap || !CGPreflightPostEventAccess()) return;
    CGPoint point = penCursor();
    CGEventRef down = CGEventCreateMouseEvent(NULL, kCGEventLeftMouseDown, point, kCGMouseButtonLeft);
    CGEventRef up = CGEventCreateMouseEvent(NULL, kCGEventLeftMouseUp, point, kCGMouseButtonLeft);
    if (!down || !up) {
        if (down) CFRelease(down);
        if (up) CFRelease(up);
        return;
    }
    CGEventSetIntegerValueField(down,kCGMouseEventClickState,1);
    CGEventSetIntegerValueField(up,kCGMouseEventClickState,1);
    penPost(down);
    penPost(up);
    if (penTest.until) ++penTest.taps;
}

static void penButtons(unsigned mask) {
    unsigned changed = mask ^ penInput.buttons;
    penInput.buttons = mask;
    if (!changed || !penInput.localKeys) return;
    for (unsigned i = 0; i < 3; ++i) {
        unsigned bit = 1u << i;
        if (!(changed & bit)) continue;
        BOOL down = (mask & bit) != 0;
        if (i == 2 && !down && penInput.focusPending) {
            penFocusRelease(nowMs());
            continue;
        }
        unsigned mode;
        if (down) {
            if (!CGPreflightPostEventAccess()) { penInput.denied = YES; continue; }
            penInput.denied = NO;
            if (i == 2 && penInput.dualFocus) {
                penInput.focusPending = YES;
                penInput.focusStart = nowMs();
                continue;
            }
            mode = pen_motion_key_mode(penInput.options, i);
            if (mode == PEN_KEY_NATIVE) continue; // pass through the physical key once
            BOOL shared = penHolding(mode);
            penInput.held[i] = mode + 1; // Keep the original action until release.
            if (shared && (mode == PEN_KEY_SCROLL || mode == PEN_KEY_RIGHT_CLICK ||
                           mode == PEN_KEY_MIDDLE_CLICK || mode == PEN_KEY_SCROLL_UP ||
                           mode == PEN_KEY_SCROLL_DOWN)) continue;
        } else {
            if (!penInput.held[i]) continue;
            mode = penInput.held[i] - 1;
            penInput.held[i] = 0;
            if (penHolding(mode)) continue;
        }
        if (mode == PEN_KEY_RIGHT_CLICK || mode == PEN_KEY_MIDDLE_CLICK) {
            BOOL right = mode == PEN_KEY_RIGHT_CLICK;
            CGEventType type = right ? (down ? kCGEventRightMouseDown : kCGEventRightMouseUp)
                                     : (down ? kCGEventOtherMouseDown : kCGEventOtherMouseUp);
            penPost(CGEventCreateMouseEvent(NULL, type, penCursor(),
                    right ? kCGMouseButtonRight : kCGMouseButtonCenter));
        } else if (down && mode == PEN_KEY_SCROLL) {
            penInput.origin = penCursor();
            penInput.remainder = 0;
        } else if (mode == PEN_KEY_SCROLL_UP || mode == PEN_KEY_SCROLL_DOWN) {
            if (down) {
                penWheelStep(mode);
                penInput.wheelNext = nowMs() + PEN_WHEEL_DELAY_MS;
            } else if (!penHolding(PEN_KEY_SCROLL_UP) && !penHolding(PEN_KEY_SCROLL_DOWN)) {
                penInput.wheelNext = 0;
            }
        } else if (down) penShortcut(mode);
    }
}

static void penScroll(void) {
    if (!penHolding(PEN_KEY_SCROLL)) return;
    CGPoint point = penCursor();
    double delta = penInput.origin.y - point.y;
    penInput.origin = point;
    // Ignore unrelated cursor movement when the pen is away from the screen.
    if (!penInput.sampled || nowMs() - penInput.sampled > 150) return;
    penInput.remainder += delta * (penInput.options & 8191) / 1000.0;
    int pixels = (int)penInput.remainder;
    penInput.remainder -= pixels;
    if (pixels) penPost(CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitPixel, 1,
        (penInput.options & 32768) ? -pixels : pixels));
}

static void penRemoved(void *context, IOReturn result, void *sender, IOHIDDeviceRef device) {
    (void)context; (void)result; (void)sender;
    if (device != penInput.source) return;
    penCancelFocus();
    penInput.wheelNext = 0;
    penButtons(0);
    penInput.source = NULL;
    penInput.sampled = penInput.reports = penInput.pressure = 0;
}

static void penReport(void *context, IOReturn result, void *sender, IOHIDReportType type,
                      uint32_t id, uint8_t *bytes, CFIndex length) {
    (void)context;
    if (result || type != kIOHIDReportTypeInput || length <= 0 || !sender) return;
    IOHIDDeviceRef device = (IOHIDDeviceRef)sender;
    if (penInput.source && device != penInput.source) return;
    if (CFGetTypeID(device) != IOHIDDeviceGetTypeID()) return;
    NSNumber *pid = (__bridge NSNumber *)IOHIDDeviceGetProperty(device, CFSTR(kIOHIDProductIDKey));
    if (id == 1) {
        int dx, dy;
        if (!pen_relative(pid.unsignedIntValue, bytes, (size_t)length, &dx, &dy) || (!dx && !dy)) return;
        if (penTest.until) ++penTest.relative;
        uint64_t now = nowMs();
        penFocusTick(now);
        if (!penInput.airActive || penInput.nativeMotion || device != penInput.source) return;
        if (!penInput.firstDelta) penInput.firstDelta = now;
        penInput.dx += dx;
        penInput.dy += dy;
        if (penInput.motionProbed) penFocusTick(now);
        return;
    }
    unsigned value;
    if (!pen_decode(pid.unsignedIntValue, id, bytes, (size_t)length, &value)) return;
    penInput.source = device;
    penInput.maximum = pen_full_scale(pid.unsignedIntValue);
    ++penInput.reports;
    if (penTest.until) {
        if (id == 2) {
            penTest.pressed |= value & ~penInput.buttons;
            penTest.released |= penInput.buttons & ~value;
        } else {
            ++penTest.samples;
            if (value && (!penTest.lightest || value < penTest.lightest)) penTest.lightest = value;
            if (value > penTest.peak) penTest.peak = value;
        }
    }
    if (id == 2) penButtons(value);
    else {
        penInput.sampled = nowMs();
        penInput.pressure = value;
    }
}

static void penMatched(void *context, IOReturn result, void *sender, IOHIDDeviceRef device) {
    (void)context; (void)result; (void)sender; (void)device;
    penSyncMap();
}

static void penStart(void) {
    penInput.manager = IOHIDManagerCreate(NULL, kIOHIDOptionsTypeNone);
    if (!penInput.manager) return;
    NSArray *matches = @[@{ @kIOHIDVendorIDKey:@0x22, @kIOHIDProductIDKey:@0x4d80 },
                         @{ @kIOHIDVendorIDKey:@0x22, @kIOHIDProductIDKey:@0x4d81 }];
    IOHIDManagerSetDeviceMatchingMultiple(penInput.manager, (__bridge CFArrayRef)matches);
    IOHIDManagerRegisterDeviceMatchingCallback(penInput.manager, penMatched, NULL);
    IOHIDManagerRegisterInputReportCallback(penInput.manager, penReport, NULL);
    IOHIDManagerRegisterDeviceRemovalCallback(penInput.manager, penRemoved, NULL);
    IOHIDManagerScheduleWithRunLoop(penInput.manager, CFRunLoopGetMain(), kCFRunLoopCommonModes);
    penInput.opened = IOHIDManagerOpen(penInput.manager, kIOHIDOptionsTypeNone) == kIOReturnSuccess;
    penSyncMap();
}

static void penStop(void) {
    if (!penInput.manager) return;
    penRestoreMap();
    penRemoved(NULL, 0, NULL, penInput.source);
    IOHIDManagerUnscheduleFromRunLoop(penInput.manager, CFRunLoopGetMain(), kCFRunLoopCommonModes);
    IOHIDManagerClose(penInput.manager, kIOHIDOptionsTypeNone);
    CFRelease(penInput.manager);
    penInput.manager = NULL;
}
