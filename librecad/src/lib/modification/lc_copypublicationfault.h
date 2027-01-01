/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef LC_COPYPUBLICATIONFAULT_H
#define LC_COPYPUBLICATIONFAULT_H

/**
 * Test-only publication faults for copy and paste.
 * Production callers leave the point at None. A matching hit consumes the
 * fault so a later retry in the same process can succeed.
 */
namespace LC_CopyPublicationFault {

enum class Point {
    None,
    Staging,
    Allocation,
    Style,
    TextStyle,
    Block,
    Layer,
    LineType,
    Rebind,
    Refresh,
    Notification
};

void set(Point point);
Point current();
bool hit(Point point);
void reset();

struct Guard {
    explicit Guard(Point point) { set(point); }
    ~Guard() { reset(); }
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;
};

} // namespace LC_CopyPublicationFault

#endif
