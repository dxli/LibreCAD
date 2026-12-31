/*
 * This file is part of LibreCAD, a 2D CAD program.
 * Copyright (C) 2026 LibreCAD.org
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef LC_RETAINEDDIMENSIONRESOURCES_H
#define LC_RETAINEDDIMENSIONRESOURCES_H

#include <cstddef>
#include <memory>
#include <vector>

#include <QString>

#include "lc_dimstyle.h"

class RS_Dimension;
class RS_Graphic;

namespace LC_RetainedDimensionResources {

/** Caller-owned discovery limits. A failed snapshot leaves the budget unchanged. */
struct Budget {
    std::size_t names = 65536;
    std::size_t styles = 4096;
    std::size_t layers = 4096;
    std::size_t blocks = 4096;
    std::size_t fonts = 4096;
    std::size_t nodes = 65536;
    std::size_t depth = 256;
};

enum class Refusal {
    None,
    InvalidSource,
    Unresolved,
    Collision,
    Limit
};

/**
 * Isolated resource snapshot for one retained dimension.
 *
 * Lookup follows the destination tables when a destination graphic is given,
 * otherwise the source graphic:
 * - dimension styles: NFC, case-insensitive
 * - layers and text styles: NFC, case-sensitive
 * - blocks: NFC, case-sensitive
 * - line types: trimmed, NFC, ASCII upper case
 *
 * If the destination already holds a matching name, that destination
 * definition wins even when the source definition differs. The snapshot
 * records those destination-winning names. Two contributing source names
 * that the same lookup would collapse, but whose definitions differ, refuse.
 * Built-in ByLayer, ByBlock and Continuous names do not need a custom record.
 * The snapshot graphic is private: source and destination tables are not
 * published or modified.
 */
struct Snapshot {
    Refusal refusal = Refusal::InvalidSource;
    std::unique_ptr<RS_Graphic> graphic;
    QString requestedStyle;
    QString resolvedStyleName;
    LC_DimStyle::RawResourceNames rawOverride;
    LC_DimStyle::RawResourceNames rawResolved;
    std::vector<QString> lineTypes;
    std::vector<QString> layers;
    std::vector<QString> arrowBlocks;
    std::vector<QString> textStyles;
    std::vector<QString> fonts;
    std::vector<QString> destinationWinningNames;
    explicit operator bool() const noexcept {
        return refusal == Refusal::None && bool(graphic);
    }
};

/** Discover and copy every resource named by the dimension, its override,
 * resolved style, retained children and contributing graphics. Failure
 * returns a refused snapshot and does not change source, destination or
 * budget. */
Snapshot stage(const RS_Dimension& source, RS_Graphic& sourceGraphic,
               RS_Graphic* destination, Budget& budget);
Snapshot stage(const RS_Dimension& source, RS_Graphic& sourceGraphic,
               RS_Graphic* destination = nullptr);

}

#endif
