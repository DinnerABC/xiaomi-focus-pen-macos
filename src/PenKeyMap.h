// SPDX-License-Identifier: GPL-2.0-only
#import <IOKit/hidsystem/IOHIDEventSystemClient.h>
#import <IOKit/hidsystem/IOHIDServiceClient.h>

// The BLE pen exposes a mouse as its primary usage, with a keyboard collection.
// Suppress only keys handled locally. Never map the SPI digitizer or a keyboard.
static IOHIDEventSystemClientRef penServices;
static IOHIDServiceClientRef mappedPen;
static NSArray *savedPenMap, *appliedPenMap;

static id penServiceProperty(IOHIDServiceClientRef service, NSString *key) {
    return CFBridgingRelease(IOHIDServiceClientCopyProperty(service, (__bridge CFStringRef)key));
}

static NSArray *penDesiredMap(NSArray *original, unsigned options, BOOL dual) {
    NSMutableArray *result = [original mutableCopy];
    const unsigned usages[] = {0x4e, 0x4b, 0x6e};
    for (unsigned i = 0; i < 3; ++i) {
        if (pen_motion_key_mode(options,i) == PEN_KEY_NATIVE && !(i == 2 && dual)) continue;
        NSNumber *src = @(0x700000000ULL | usages[i]);
        for (NSDictionary *pair in original) {
            if ([pair[@"HIDKeyboardModifierMappingSrc"] isEqual:src]) [result removeObject:pair];
        }
        [result addObject:@{@"HIDKeyboardModifierMappingSrc":src,
                            @"HIDKeyboardModifierMappingDst":@0x700000000ULL}];
    }
    return result;
}

static void penRestoreMap(void) {
    if (!mappedPen) return;
    if (appliedPenMap && [penServiceProperty(mappedPen,@"UserKeyMapping") isEqual:appliedPenMap])
        IOHIDServiceClientSetProperty(mappedPen,CFSTR("UserKeyMapping"),(__bridge CFArrayRef)savedPenMap);
    CFRelease(mappedPen);
    mappedPen = NULL;
    savedPenMap = appliedPenMap = nil;
}

static void penSyncMap(void) {
    if (!penInput.localKeys || !penInput.opened || penInput.buttons) return;
    if (!CGPreflightPostEventAccess()) { penRestoreMap(); return; }
    if (!penServices) penServices = IOHIDEventSystemClientCreateSimpleClient(NULL);
    if (!penServices) return;
    NSArray *services = CFBridgingRelease(IOHIDEventSystemClientCopyServices(penServices));
    for (id item in services) {
        IOHIDServiceClientRef service = (__bridge IOHIDServiceClientRef)item;
        if (![penServiceProperty(service,@"VendorID") isEqual:@0x22] ||
            ![penServiceProperty(service,@"ProductID") isEqual:@0x4d80] ||
            ![penServiceProperty(service,@"Transport") isEqual:@"Bluetooth Low Energy"] ||
            ![penServiceProperty(service,@"Product") isEqual:@"Xiaomi Focus Pen"]) continue;
        if (mappedPen && !CFEqual(IOHIDServiceClientGetRegistryID(mappedPen),
                                   IOHIDServiceClientGetRegistryID(service))) penRestoreMap();
        NSArray *current = penServiceProperty(service,@"UserKeyMapping") ?: @[];
        if (![current isKindOfClass:NSArray.class]) return;
        if (!mappedPen) {
            mappedPen = (IOHIDServiceClientRef)CFRetain(service);
            savedPenMap = [current copy];
        }
        if (appliedPenMap && ![current isEqual:appliedPenMap] && ![current isEqual:savedPenMap])
            return; // Another application changed the mapping.
        NSArray *desired = penDesiredMap(savedPenMap,penInput.options,penInput.dualFocus);
        if ([current isEqual:desired]) return;
        if (IOHIDServiceClientSetProperty(service,CFSTR("UserKeyMapping"),(__bridge CFArrayRef)desired) &&
            [penServiceProperty(service,@"UserKeyMapping") isEqual:desired]) {
            appliedPenMap = desired;
            fprintf(stderr,"pen-map: BLE mapping verified (%lu entries)\n",(unsigned long)desired.count);
        }
        return;
    }
    penRestoreMap();
}
