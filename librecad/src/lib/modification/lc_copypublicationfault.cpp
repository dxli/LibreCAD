/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
#include "lc_copypublicationfault.h"

namespace LC_CopyPublicationFault {
namespace {
Point g_point = Point::None;
}

void set(Point point) {
    g_point = point;
}

Point current() {
    return g_point;
}

bool hit(Point point) {
    if (g_point != point) return false;
    g_point = Point::None;
    return true;
}

void reset() {
    g_point = Point::None;
}

} // namespace LC_CopyPublicationFault
