// SPDX-License-Identifier: GPL-2.0-only
#pragma once
enum { PenListen = 1, PenPost = 2, PenBluetooth = 4 };

static inline unsigned penAccessMissing(int localPressure, int localKeys, int listen, int post) {
    return ((localPressure || localKeys) && !listen ? PenListen : 0) |
           (localKeys && !post ? PenPost : 0);
}

// Only the user's explicit settings trip can trigger one refresh. A new
// process never inherits pending state, even if permission was declined.
static inline int penNeedsRefresh(unsigned *pending, unsigned missing) {
    unsigned requested = *pending;
    *pending = 0;
    return (requested & missing) != 0;
}

static inline unsigned penRequired(int pressure, int keys) {
    return PenBluetooth | penAccessMissing(pressure,keys,0,0);
}
static inline unsigned penMissing(unsigned required, int bluetooth, int listen, int post) {
    unsigned granted = (bluetooth ? PenBluetooth : 0) | (listen ? PenListen : 0) | (post ? PenPost : 0);
    return required & ~granted;
}
