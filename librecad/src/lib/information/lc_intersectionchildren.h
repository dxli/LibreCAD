/*
 * This file is part of LibreCAD, a 2D CAD program.
 * Copyright (C) 2026 LibreCAD.org
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef LC_INTERSECTIONCHILDREN_H
#define LC_INTERSECTIONCHILDREN_H

#include "rs_entitycontainer.h"

namespace lc {

inline bool walksIntersectionChildren(const RS2::EntityType type) {
    return type == RS2::EntityPolyline || type == RS2::EntityContainer
        || type == RS2::EntityHatch || type == RS2::EntityInsert
        || type == RS2::EntityGraphic || type == RS2::EntityBlock;
}

// An offset curve keeps its displayed locus in a spline cache. Its rtti is not
// EntitySpline, so consumers have to name both types.
inline bool isSplineCache(const RS2::EntityType type) {
    return type == RS2::EntitySpline || type == RS2::EntityOffsetCurve;
}

inline bool hatchHasBoundaryLoop(const RS_EntityContainer& container) {
    for (const RS_Entity* child : container) {
        if (child != nullptr && child->isContainer()) {
            return true;
        }
    }
    return false;
}

// A polyline, a plain container or an insert contributes every direct child.
// A hatch keeps fill-pattern lines as direct children; those lines are not the
// boundary when a loop container is present. A hatch whose only children
// are direct boundary entities still contributes those children.
template <typename Fn>
void forEachIntersectionChild(const RS_EntityContainer& container, Fn&& visit) {
    const bool boundaryLoopsOnly = container.rtti() == RS2::EntityHatch
        && hatchHasBoundaryLoop(container);
    for (const RS_Entity* child : container) {
        if (child == nullptr) {
            continue;
        }
        if (boundaryLoopsOnly && !child->isContainer()) {
            continue;
        }
        visit(child);
    }
}

} // namespace lc

#endif
