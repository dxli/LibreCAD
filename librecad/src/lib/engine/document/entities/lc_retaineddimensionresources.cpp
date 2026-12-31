/*
 * This file is part of LibreCAD, a 2D CAD program.
 * Copyright (C) 2026 LibreCAD.org
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "lc_retaineddimensionresources.h"

#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "lc_dimstyleslist.h"
#include "lc_linetype.h"
#include "lc_linetypelist.h"
#include "lc_linetypenames.h"
#include "lc_textstyle.h"
#include "lc_textstylelist.h"
#include "rs_block.h"
#include "rs_blocklist.h"
#include "rs_dimension.h"
#include "rs_dimaligned.h"
#include "rs_dimlinear.h"
#include "rs_entitycontainer.h"
#include "rs_font.h"
#include "rs_fontlist.h"
#include "rs_graphic.h"
#include "rs_layer.h"
#include "rs_layerlist.h"
#include "rs_mtext.h"
#include "rs_pen.h"

namespace LC_RetainedDimensionResources {
namespace {

QString nfc(const QString& name) {
    return name.normalized(QString::NormalizationForm_C);
}

QString dimKey(const QString& name) {
    return nfc(name).toCaseFolded();
}

QString layerKey(const QString& name) {
    return nfc(name);
}

QString textKey(const QString& name) {
    return nfc(name);
}

QString blockKey(const QString& name) {
    return nfc(name);
}

QString lineKey(const QString& name) {
    return LC_LineTypeNames::foldName(name.trimmed());
}

bool builtInLineType(const QString& name) {
    const QString key = lineKey(name);
    return key.isEmpty() || key == QStringLiteral("BYLAYER") || key == QStringLiteral("BYBLOCK") ||
        key == QStringLiteral("CONTINUOUS") || LC_LineTypeList::isBuiltInName(name);
}

bool charge(std::size_t& remaining, std::size_t amount) {
    if (amount > remaining) return false;
    remaining -= amount;
    return true;
}

bool sameRaw(const LC_DimStyle& left, const LC_DimStyle& right) {
    std::size_t leftUnits = 1048576, rightUnits = 1048576;
    const auto a = left.trySnapshotRawResourceNames(leftUnits);
    const auto b = right.trySnapshotRawResourceNames(rightUnits);
    if (!a || !b) return false;
    return a->styleName == b->styleName && a->textStyle == b->textStyle &&
        a->dimensionLineType == b->dimensionLineType &&
        a->firstExtensionLineType == b->firstExtensionLineType &&
        a->secondExtensionLineType == b->secondExtensionLineType &&
        a->sameArrowBlock == b->sameArrowBlock && a->firstArrowBlock == b->firstArrowBlock &&
        a->secondArrowBlock == b->secondArrowBlock && a->leaderArrowBlock == b->leaderArrowBlock;
}

LC_DimStyle* findDimStyle(RS_Graphic& graphic, const QString& name, RS2::EntityType type) {
    return graphic.getDimStyleByName(name, type);
}

} // namespace

Snapshot stage(const RS_Dimension& source, RS_Graphic& sourceGraphic, RS_Graphic* destination) {
    Budget budget;
    return stage(source, sourceGraphic, destination, budget);
}

Snapshot stage(const RS_Dimension& source, RS_Graphic& sourceGraphic,
               RS_Graphic* destination, Budget& budget) {
    Snapshot result;
    if ((typeid(source) != typeid(RS_DimAligned) && typeid(source) != typeid(RS_DimLinear)) ||
        !source.isOwner()) {
        result.refusal = Refusal::InvalidSource;
        return result;
    }
    try {
        auto remaining = budget;
        RS_Graphic& lookup = destination ? *destination : sourceGraphic;
        auto snapshot = std::make_unique<RS_Graphic>();
        snapshot->initForNewDocument();

        std::unordered_map<QString, const LC_DimStyle*> sourceStyles;
        std::unordered_set<QString> seenLineTypes, seenLayers, seenBlocks, seenTextStyles, seenFonts;
        std::vector<QString> pendingBlocks;

        const auto rememberDestinationWin = [&](const QString& name) {
            result.destinationWinningNames.push_back(name);
        };

        const auto copyLineType = [&](const QString& name) -> Refusal {
            if (builtInLineType(name)) return Refusal::None;
            const QString key = lineKey(name);
            if (!seenLineTypes.insert(key).second) return Refusal::None;
            if (!charge(remaining.names, static_cast<std::size_t>(name.size()) + 1)) return Refusal::Limit;
            LC_LineType* chosen = lookup.getLineTypeList().find(name);
            LC_LineType* fromSource = sourceGraphic.getLineTypeList().find(name);
            if (destination && chosen && fromSource && chosen != fromSource &&
                (chosen->pattern != fromSource->pattern || chosen->name != fromSource->name)) {
                rememberDestinationWin(name);
            }
            if (!chosen) chosen = fromSource;
            if (!chosen) return Refusal::Unresolved;
            auto* copy = new LC_LineType(chosen->name);
            copy->description = chosen->description;
            copy->pattern = chosen->pattern;
            copy->origin = chosen->origin;
            copy->hasImportedRecord = chosen->hasImportedRecord;
            if (!snapshot->addLineType(copy)) return Refusal::Unresolved;
            result.lineTypes.push_back(chosen->name);
            return Refusal::None;
        };

        const auto copyLayer = [&](const RS_Layer* layer) -> Refusal {
            if (!layer) return Refusal::None;
            const QString name = layer->getName();
            const QString key = layerKey(name);
            if (!seenLayers.insert(key).second) return Refusal::None;
            if (!charge(remaining.layers, 1) ||
                !charge(remaining.names, static_cast<std::size_t>(name.size()) + 1)) return Refusal::Limit;
            RS_Layer* chosen = lookup.getLayerList()->find(name);
            RS_Layer* fromSource = sourceGraphic.getLayerList()->find(name);
            if (!chosen) chosen = const_cast<RS_Layer*>(layer);
            if (destination && lookup.getLayerList()->find(name) && fromSource &&
                lookup.getLayerList()->find(name) != fromSource) {
                rememberDestinationWin(name);
            }
            if (!chosen) return Refusal::Unresolved;
            if (!snapshot->getLayerList()->find(chosen->getName()))
                snapshot->addLayer(chosen->clone());
            result.layers.push_back(chosen->getName());
            const auto pen = chosen->getPen();
            return copyLineType(pen.getLineTypeName());
        };

        const auto copyFont = [&](const QString& name) -> Refusal {
            if (name.trimmed().isEmpty()) return Refusal::None;
            const QString key = nfc(name).toCaseFolded();
            if (!seenFonts.insert(key).second) return Refusal::None;
            if (!charge(remaining.fonts, 1) ||
                !charge(remaining.names, static_cast<std::size_t>(name.size()) + 1)) return Refusal::Limit;
            if (!RS_FONTLIST->requestFont(name)) return Refusal::Unresolved;
            result.fonts.push_back(name);
            return Refusal::None;
        };

        const auto copyTextStyle = [&](const QString& name) -> Refusal {
            if (name.trimmed().isEmpty()) return Refusal::None;
            const QString key = textKey(name);
            if (!seenTextStyles.insert(key).second) return Refusal::None;
            if (!charge(remaining.styles, 1) ||
                !charge(remaining.names, static_cast<std::size_t>(name.size()) + 1)) return Refusal::Limit;
            LC_TextStyle* chosen = lookup.getTextStyleList()->find(name);
            LC_TextStyle* fromSource = sourceGraphic.getTextStyleList()->find(name);
            if (destination && chosen && fromSource && chosen != fromSource &&
                chosen->getFontName() != fromSource->getFontName()) {
                rememberDestinationWin(name);
            }
            if (!chosen) chosen = fromSource;
            if (!chosen) {
                // Dimension labels store DIMTXSTY on the MText. When the
                // drawing has no matching text-style record, update() treats
                // that name as a font, so the snapshot does the same.
                result.textStyles.push_back(name);
                return copyFont(name);
            }
            if (!snapshot->getTextStyleList()->find(chosen->getName()))
                snapshot->getTextStyleList()->addStyle(new LC_TextStyle(*chosen));
            result.textStyles.push_back(chosen->getName());
            if (auto refused = copyFont(chosen->getFontName()); refused != Refusal::None) return refused;
            return copyFont(chosen->getBigFont());
        };

        const auto copyBlock = [&](const QString& name) -> Refusal {
            if (name.trimmed().isEmpty()) return Refusal::None;
            const QString key = blockKey(name);
            if (!seenBlocks.insert(key).second) return Refusal::None;
            if (!charge(remaining.blocks, 1) ||
                !charge(remaining.names, static_cast<std::size_t>(name.size()) + 1)) return Refusal::Limit;
            RS_Block* chosen = lookup.getBlockList()->find(name);
            RS_Block* fromSource = sourceGraphic.getBlockList()->find(name);
            if (destination && chosen && fromSource && chosen != fromSource)
                rememberDestinationWin(name);
            if (!chosen) chosen = fromSource;
            if (!chosen) return Refusal::Unresolved;
            if (!snapshot->getBlockList()->find(chosen->getName())) {
                auto* cloned = dynamic_cast<RS_Block*>(chosen->clone());
                if (!cloned) return Refusal::Unresolved;
                cloned->reparent(snapshot.get());
                if (!snapshot->getBlockList()->add(cloned, false)) {
                    delete cloned;
                    return Refusal::Unresolved;
                }
            }
            result.arrowBlocks.push_back(chosen->getName());
            pendingBlocks.push_back(chosen->getName());
            return Refusal::None;
        };

        const auto copyDimStyle = [&](LC_DimStyle* style) -> Refusal {
            if (!style) return Refusal::Unresolved;
            if (destination) {
                if (LC_DimStyle* destStyle = destination->getDimStyleList()->findByName(style->getName())) {
                    if (destStyle != style && !sameRaw(*destStyle, *style))
                        rememberDestinationWin(style->getName());
                    style = destStyle;
                }
            }
            const QString name = style->getName();
            const QString key = dimKey(name);
            if (const auto found = sourceStyles.find(key); found != sourceStyles.end()) {
                if (found->second != style && !sameRaw(*found->second, *style)) return Refusal::Collision;
                return Refusal::None;
            }
            if (!destination || !destination->getDimStyleList()->findByName(name)) {
                for (auto* other : *sourceGraphic.getDimStyleList()->getStylesList()) {
                    if (other && other != style && dimKey(other->getName()) == key &&
                        !sameRaw(*other, *style)) {
                        return Refusal::Collision;
                    }
                }
            }
            sourceStyles.emplace(key, style);
            if (!charge(remaining.styles, 1) ||
                !charge(remaining.names, static_cast<std::size_t>(name.size()) + 1)) return Refusal::Limit;
            std::size_t rawUnits = remaining.names;
            const auto raw = style->trySnapshotRawResourceNames(rawUnits);
            if (!raw) return Refusal::Limit;
            remaining.names = rawUnits;
            if (!snapshot->getDimStyleList()->findByName(name))
                snapshot->getDimStyleList()->addDimStyle(style->getCopy());
            if (auto refused = copyTextStyle(style->text()->style()); refused != Refusal::None) return refused;
            if (auto refused = copyLineType(style->dimensionLine()->lineTypeName()); refused != Refusal::None) return refused;
            if (auto refused = copyLineType(style->extensionLine()->lineTypeFirstRaw()); refused != Refusal::None) return refused;
            if (auto refused = copyLineType(style->extensionLine()->lineTypeSecondRaw()); refused != Refusal::None) return refused;
            if (auto refused = copyBlock(style->arrowhead()->sameBlockName()); refused != Refusal::None) return refused;
            if (auto refused = copyBlock(style->arrowhead()->arrowHeadBlockNameFirst()); refused != Refusal::None) return refused;
            if (auto refused = copyBlock(style->arrowhead()->arrowHeadBlockNameSecond()); refused != Refusal::None) return refused;
            if (auto refused = copyBlock(style->leader()->arrowBlockName()); refused != Refusal::None) return refused;
            return Refusal::None;
        };

        result.requestedStyle = source.getStyle();
        LC_DimStyle* sourceResolved = findDimStyle(sourceGraphic, source.getStyle(), source.rtti());
        LC_DimStyle* destResolved = destination ? findDimStyle(*destination, source.getStyle(), source.rtti()) : nullptr;
        LC_DimStyle* resolved = destResolved ? destResolved : sourceResolved;
        if (!resolved) resolved = sourceGraphic.getFallBackDimStyleFromVars();
        if (!resolved) {
            result.refusal = Refusal::Unresolved;
            return result;
        }
        if (destination && destResolved && sourceResolved && destResolved != sourceResolved &&
            !sameRaw(*destResolved, *sourceResolved)) {
            rememberDestinationWin(source.getStyle());
        }
        result.resolvedStyleName = resolved->getName();
        if (auto refused = copyDimStyle(resolved); refused != Refusal::None) {
            result.refusal = refused;
            return result;
        }
        if (sourceResolved && sourceResolved != resolved) {
            if (auto refused = copyDimStyle(sourceResolved); refused != Refusal::None) {
                result.refusal = refused;
                return result;
            }
        }
        if (auto* fallback = sourceGraphic.getFallBackDimStyleFromVars()) {
            if (fallback != resolved) {
                if (auto refused = copyDimStyle(fallback); refused != Refusal::None) {
                    result.refusal = refused;
                    return result;
                }
            }
        }
        if (const auto* overrideStyle = source.getDimStyleOverride()) {
            std::size_t rawUnits = remaining.names;
            auto raw = overrideStyle->trySnapshotRawResourceNames(rawUnits);
            if (!raw) {
                result.refusal = Refusal::Limit;
                return result;
            }
            remaining.names = rawUnits;
            result.rawOverride = *raw;
            auto* overrideCopy = overrideStyle->getCopy();
            if (auto refused = copyTextStyle(overrideStyle->text()->style()); refused != Refusal::None) {
                delete overrideCopy;
                result.refusal = refused;
                return result;
            }
            if (auto refused = copyLineType(overrideStyle->dimensionLine()->lineTypeName()); refused != Refusal::None) {
                delete overrideCopy;
                result.refusal = refused;
                return result;
            }
            if (auto refused = copyLineType(overrideStyle->extensionLine()->lineTypeFirstRaw()); refused != Refusal::None) {
                delete overrideCopy;
                result.refusal = refused;
                return result;
            }
            if (auto refused = copyLineType(overrideStyle->extensionLine()->lineTypeSecondRaw()); refused != Refusal::None) {
                delete overrideCopy;
                result.refusal = refused;
                return result;
            }
            if (auto refused = copyBlock(overrideStyle->arrowhead()->sameBlockName()); refused != Refusal::None) {
                delete overrideCopy;
                result.refusal = refused;
                return result;
            }
            if (auto refused = copyBlock(overrideStyle->arrowhead()->arrowHeadBlockNameFirst()); refused != Refusal::None) {
                delete overrideCopy;
                result.refusal = refused;
                return result;
            }
            if (auto refused = copyBlock(overrideStyle->arrowhead()->arrowHeadBlockNameSecond()); refused != Refusal::None) {
                delete overrideCopy;
                result.refusal = refused;
                return result;
            }
            if (auto refused = copyBlock(overrideStyle->leader()->arrowBlockName()); refused != Refusal::None) {
                delete overrideCopy;
                result.refusal = refused;
                return result;
            }
            snapshot->getDimStyleList()->addDimStyle(overrideCopy);
        }
        std::size_t resolvedUnits = 1048576;
        if (auto raw = resolved->trySnapshotRawResourceNames(resolvedUnits)) result.rawResolved = *raw;

        struct Node { const RS_Entity* entity; std::size_t depth; };
        std::vector<Node> pending{{&source, 0}};
        std::unordered_set<const RS_Entity*> seen;
        while (!pending.empty()) {
            const auto node = pending.back();
            pending.pop_back();
            if (!node.entity || node.depth > remaining.depth || remaining.nodes == 0 ||
                !seen.insert(node.entity).second) {
                result.refusal = Refusal::Limit;
                return result;
            }
            --remaining.nodes;
            if (auto refused = copyLayer(node.entity->getLayer(false)); refused != Refusal::None) {
                result.refusal = refused;
                return result;
            }
            const auto pen = node.entity->getPen(false);
            if (auto refused = copyLineType(pen.getLineTypeName()); refused != Refusal::None) {
                result.refusal = refused;
                return result;
            }
            if (const auto* text = dynamic_cast<const RS_MText*>(node.entity)) {
                if (auto refused = copyTextStyle(text->getStyle()); refused != Refusal::None) {
                    result.refusal = refused;
                    return result;
                }
            }
            if (const auto* container = dynamic_cast<const RS_EntityContainer*>(node.entity)) {
                if (!container->isOwner() || container->size() > remaining.nodes) {
                    result.refusal = Refusal::Limit;
                    return result;
                }
                for (const auto* child : *container) pending.push_back({child, node.depth + 1});
            }
        }

        for (const auto& name : pendingBlocks) {
            RS_Block* block = snapshot->getBlockList()->find(name);
            if (!block) continue;
            for (auto* child : *block) {
                if (!child) continue;
                if (auto refused = copyLayer(child->getLayer(false)); refused != Refusal::None) {
                    result.refusal = refused;
                    return result;
                }
                if (auto refused = copyLineType(child->getPen(false).getLineTypeName()); refused != Refusal::None) {
                    result.refusal = refused;
                    return result;
                }
            }
        }

        result.graphic = std::move(snapshot);
        result.refusal = Refusal::None;
        budget = remaining;
        return result;
    } catch (const std::bad_alloc&) {
        result.refusal = Refusal::Limit;
        result.graphic.reset();
        return result;
    }
}

} // namespace LC_RetainedDimensionResources
