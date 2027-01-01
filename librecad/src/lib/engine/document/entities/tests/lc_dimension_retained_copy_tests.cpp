/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// D.1 characterization: current copy/paste of a stale displayed dimension.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "lc_actiontestsupport.h"
#include "lc_copyutils.h"
#include "lc_dimarc.h"
#include "lc_dimarrowblock.h"
#include "lc_dimordinate.h"
#include "lc_dimstyle.h"
#include "lc_filtertestsupport.h"
#include "lc_sourcefonts.h"
#include "rs_block.h"
#include "rs_clipboard.h"
#include "rs_dimaligned.h"
#include "rs_dimangular.h"
#include "rs_dimdiametric.h"
#include "rs_dimlinear.h"
#include "rs_dimradial.h"
#include "rs_font.h"
#include "rs_fontlist.h"
#include "rs_graphic.h"
#include "rs_insert.h"
#include "rs_layer.h"
#include "rs_line.h"
#include "rs_mtext.h"

namespace {
RS_MText* firstLabel(RS_EntityContainer& container) {
    for (auto* child : container) {
        if (auto* text = dynamic_cast<RS_MText*>(child)) return text;
    }
    return nullptr;
}

void collectGlyphs(RS_Entity* entity, std::vector<RS_Insert*>& glyphs) {
    if (auto* glyph = dynamic_cast<RS_Insert*>(entity)) glyphs.push_back(glyph);
    if (auto* container = dynamic_cast<RS_EntityContainer*>(entity)) {
        for (auto* child : *container) if (child) collectGlyphs(child, glyphs);
    }
}

std::vector<RS_Insert*> glyphsOf(RS_MText& text) {
    std::vector<RS_Insert*> glyphs;
    collectGlyphs(&text, glyphs);
    return glyphs;
}

std::vector<LC_DimArrow*> arrowsOf(RS_EntityContainer& container) {
    std::vector<LC_DimArrow*> arrows;
    for (auto* child : container) {
        if (auto* arrow = dynamic_cast<LC_DimArrow*>(child)) arrows.push_back(arrow);
    }
    return arrows;
}

RS_DimAligned* addStaleAligned(RS_EntityContainer& parent, RS_Insert*& hiddenGlyph, RS_Insert*& visibleGlyph) {
    RS_DimensionData data;
    data.definitionPoint = {10, 3};
    data.middleOfText = {5, 3};
    data.text = QStringLiteral("<>");
    data.style = QStringLiteral("Standard");
    auto* dimension = new RS_DimAligned(&parent, data, RS_DimAlignedData({0, 0}, {10, 0}));
    LC_DimStyle style;
    style.dimensionLine()->setLineType(QStringLiteral("CachedOnlyDash"));
    dimension->setDimStyleOverride(&style);
    parent.addEntity(dimension);
    dimension->update();
    auto* text = firstLabel(*dimension);
    REQUIRE(text);
    const auto glyphs = glyphsOf(*text);
    REQUIRE(glyphs.size() >= 2);
    hiddenGlyph = glyphs.front();
    visibleGlyph = glyphs.back();
    REQUIRE(hiddenGlyph != visibleGlyph);
    hiddenGlyph->setVisible(false);
    REQUIRE(visibleGlyph->isVisible());
    dimension->setExtensionPoint2({20, 0});
    REQUIRE(dimension->getMeasuredValue());
    CHECK(*dimension->getMeasuredValue() == Catch::Approx(20.));
    CHECK(RS_MText::toPlainLine(text->getText()).contains(QStringLiteral("10")));
    return dimension;
}

void pasteClipboard(RS_Graphic& destination, const LC_CopyUtils::RS_PasteData& data) {
    lc::test::TestGraphicView view;
    destination.undoableModify(view.getViewPort(), [&](LC_DocumentModificationBatch& ctx) {
        LC_CopyUtils::paste(data, &destination, ctx);
        ctx.dontSetActiveLayerAndPen();
        return true;
    });
}

RS_Dimension* makeSubtype(RS_EntityContainer& parent, const std::size_t kind, const RS_DimensionData& data) {
    switch (kind) {
    case 0: return new RS_DimAligned(&parent, data, {{0, 0}, {10, 0}});
    case 1: return new RS_DimLinear(&parent, data, {{0, 0}, {10, 0}, 0, 0});
    case 2: return new RS_DimAngular(&parent, data, {{1, 0}, {0, 0}, {0, 0}, {1, -1}});
    case 3: return new RS_DimDiametric(&parent, data, {{4, 0}, 0});
    case 4: return new RS_DimRadial(&parent, data, {{4, 0}, 0});
    case 5: return new LC_DimOrdinate(&parent, data, {{4, 0}, {4, 3}, true});
    case 6: return new LC_DimArc(&parent, data, {4, 6, {0, 0}, {0, 1}, {1, 0}});
    default: return nullptr;
    }
}
}

TEST_CASE("Stale aligned dimension inventory keeps definition and display separate",
          "[copy][dimension][retained][characterization]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    RS_Graphic drawing;
    drawing.initForNewDocument();
    RS_Insert* hiddenGlyph = nullptr;
    RS_Insert* visibleGlyph = nullptr;
    auto* dimension = addStaleAligned(drawing, hiddenGlyph, visibleGlyph);
    auto* text = firstLabel(*dimension);
    REQUIRE(text);
    const auto arrows = arrowsOf(*dimension);
    REQUIRE(arrows.size() >= 2);
    CHECK(dimension->rtti() == RS2::EntityDimAligned);
    CHECK(dimension->getDefinitionPoint() == RS_Vector(10, 3));
    CHECK(dimension->getMiddleOfText() == RS_Vector(5, 3));
    CHECK(dimension->getExtensionPoint1() == RS_Vector(0, 0));
    CHECK(dimension->getExtensionPoint2() == RS_Vector(20, 0));
    CHECK(dimension->getText() == QStringLiteral("<>"));
    CHECK(dimension->getStyle() == QStringLiteral("Standard"));
    CHECK(dimension->getMeasurement() == Catch::Approx(10.));
    REQUIRE(dimension->getDimStyleOverride());
    CHECK(dimension->getDimStyleOverride()->dimensionLine()->lineTypeName() == "CachedOnlyDash");
    CHECK(text->getParent() == dimension);
    REQUIRE(text->count() > 0);
    auto* line = dynamic_cast<RS_EntityContainer*>(text->entityAt(0));
    REQUIRE(line);
    CHECK(line->isOwner());
    CHECK(line->getParent() == text);
    CHECK(hiddenGlyph->getParent() == text);
    CHECK(visibleGlyph->getParent() == text);
    CHECK_FALSE(hiddenGlyph->isVisible());
    CHECK(visibleGlyph->isVisible());
    REQUIRE(hiddenGlyph->getData().blockSource);
    CHECK(hiddenGlyph->getData().blockSource != drawing.getBlockList());
    auto* font = RS_FONTLIST->requestFont(text->getData().style);
    REQUIRE(font);
    auto hiddenName = hiddenGlyph->getName();
    auto* hiddenFont = RS_FONTLIST->fontForLetter(*font, hiddenName);
    REQUIRE(hiddenFont);
    CHECK(hiddenGlyph->getData().blockSource == hiddenFont->getLetterList());
    REQUIRE(hiddenGlyph->getBlockForInsert());
    CHECK(arrows.front()->getParent() == dimension);
    CHECK(drawing.findBlock(hiddenGlyph->getName()) == nullptr);
}

TEST_CASE("Disabled INSERT refuses a transformed stale dimension with hidden glyphs",
          "[copy][dimension][retained][characterization]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    RS_Graphic drawing;
    drawing.initForNewDocument();
    auto* block = new RS_Block(&drawing, RS_BlockData(QStringLiteral("HiddenDimCache"), {0, 0}, false));
    drawing.addBlock(block);
    block->addEntity(new RS_Line(block, {0, 0}, {2, 0}));
    auto* insert = new RS_Insert(&drawing,
        RS_InsertData(QStringLiteral("HiddenDimCache"), {0, 0}, {1, 1}, 0, 1, 1, {0, 0}));
    drawing.addEntity(insert);
    insert->setUpdateEnabled(false);
    insert->clear();
    RS_Insert* hiddenGlyph = nullptr;
    RS_Insert* visibleGlyph = nullptr;
    auto* dimension = addStaleAligned(*insert, hiddenGlyph, visibleGlyph);
    auto* text = firstLabel(*dimension);
    REQUIRE(text);
    const auto arrows = arrowsOf(*dimension);
    REQUIRE_FALSE(arrows.empty());
    std::vector<RS_Entity*> children;
    for (auto* child : *dimension) children.push_back(child);
    const auto rendered = text->getText();
    const auto textPoint = text->getInsertionPoint();
    const auto arrowPoint = arrows.front()->getPosition();
    const auto hiddenMin = hiddenGlyph->getMin();
    const auto visibleMin = visibleGlyph->getMin();
    auto* sibling = new RS_Line(&drawing, {40, 0}, {41, 0});
    drawing.addEntity(sibling);
    drawing.select(QList<RS_Entity*>{insert, sibling}, true);
    QList<RS_Entity*> selection{insert, sibling};
    const auto copied = LC_CopyUtils::copy({1, 2}, selection, &drawing);
    REQUIRE(copied.size() == 1);
    CHECK(copied.front() == sibling);
    CHECK_FALSE(insert->isUpdateEnabled());
    REQUIRE(insert->count() == 1);
    CHECK(insert->entityAt(0) == dimension);
    REQUIRE(dimension->count() == children.size());
    for (std::size_t i = 0; i < children.size(); ++i)
        CHECK(dimension->entityAt(static_cast<int>(i)) == children[i]);
    CHECK(text->getText() == rendered);
    CHECK(text->getInsertionPoint() == textPoint);
    CHECK(arrows.front()->getPosition() == arrowPoint);
    CHECK(hiddenGlyph->getParent() == text);
    CHECK(visibleGlyph->getParent() == text);
    CHECK_FALSE(hiddenGlyph->isVisible());
    CHECK(visibleGlyph->isVisible());
    CHECK(hiddenGlyph->getMin() == hiddenMin);
    CHECK(visibleGlyph->getMin() == visibleMin);
    CHECK(dimension->getExtensionPoint2() == RS_Vector(20, 0));
    CHECK(dimension->getMeasurement() == Catch::Approx(10.));
    auto* clipboard = RS_Clipboard::instance()->getGraphic();
    REQUIRE(clipboard);
    CHECK(clipboard->findBlock(QStringLiteral("HiddenDimCache")) == nullptr);
    CHECK(clipboard->count() == 1);
    CHECK(clipboard->entityAt(0)->rtti() == RS2::EntityLine);
}

TEST_CASE("Top-level copy refuses a stale aligned dimension with an unresolved override linetype",
          "[copy][dimension][retained][characterization]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    RS_Graphic drawing;
    drawing.initForNewDocument();
    RS_Insert* hiddenGlyph = nullptr;
    RS_Insert* visibleGlyph = nullptr;
    auto* dimension = addStaleAligned(drawing, hiddenGlyph, visibleGlyph);
    auto* text = firstLabel(*dimension);
    REQUIRE(text);
    const auto arrows = arrowsOf(*dimension);
    REQUIRE_FALSE(arrows.empty());
    const auto sourceText = text->getInsertionPoint();
    const auto sourceArrow = arrows.front()->getPosition();
    const auto sourceRendered = text->getText();
    drawing.select(QList<RS_Entity*>{dimension}, true);
    QList<RS_Entity*> selection{dimension};
    const auto copied = LC_CopyUtils::copy({1, 2}, selection, &drawing);
    CHECK(copied.empty());
    CHECK(dimension->getExtensionPoint2() == RS_Vector(20, 0));
    CHECK(text->getText() == sourceRendered);
    CHECK(text->getInsertionPoint() == sourceText);
    CHECK(arrows.front()->getPosition() == sourceArrow);
    CHECK_FALSE(hiddenGlyph->isVisible());
    CHECK(visibleGlyph->isVisible());
    CHECK(dimension->getMeasurement() == Catch::Approx(10.));
    auto* clipboard = RS_Clipboard::instance()->getGraphic();
    REQUIRE(clipboard);
    CHECK(clipboard->count() == 0);
    CHECK(drawing.findLineType(QStringLiteral("CachedOnlyDash")) == nullptr);
}

TEST_CASE("Paste refuses a stale aligned dimension whose override linetype is unresolved",
          "[copy][paste][dimension][retained][characterization]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    RS_Graphic source;
    source.initForNewDocument();
    RS_Insert* hiddenGlyph = nullptr;
    RS_Insert* visibleGlyph = nullptr;
    auto* dimension = addStaleAligned(source, hiddenGlyph, visibleGlyph);
    auto* text = firstLabel(*dimension);
    REQUIRE(text);
    const auto sourceRendered = text->getText();
    source.select(QList<RS_Entity*>{dimension}, true);
    QList<RS_Entity*> selection{dimension};
    CHECK(LC_CopyUtils::copy({1, 2}, selection, &source).empty());

    RS_Graphic destination;
    destination.initForNewDocument();
    auto* conflict = new RS_Line(&destination, {0, 0}, {1, 0});
    destination.addEntity(conflict);
    auto* destStyle = destination.getResolvedDimStyle(QStringLiteral("Standard"), RS2::EntityDimAligned);
    REQUIRE(destStyle);
    destStyle->text()->setHeight(7.5);
    auto* destLayer = destination.findLayer(QStringLiteral("0"));
    REQUIRE(destLayer);
    destLayer->setName(QStringLiteral("Conflict"));
    const auto destCount = destination.count();
    pasteClipboard(destination, LC_CopyUtils::RS_PasteData({10, 20}, 1.0, 0.0));
    CHECK(dimension->getExtensionPoint2() == RS_Vector(20, 0));
    CHECK(text->getText() == sourceRendered);
    CHECK_FALSE(hiddenGlyph->isVisible());
    CHECK(destination.entityAt(0) == conflict);
    CHECK(destStyle->text()->height() == Catch::Approx(7.5));
    CHECK(destination.count() == destCount);
    CHECK(destination.findLayer(QStringLiteral("Conflict")));
}

TEST_CASE("Top-level copy currently accepts most built-in dimension subtypes",
          "[copy][dimension][retained][characterization]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    const std::vector<RS2::EntityType> expected{RS2::EntityDimAligned, RS2::EntityDimLinear,
        RS2::EntityDimAngular, RS2::EntityDimDiametric, RS2::EntityDimRadial,
        RS2::EntityDimOrdinate, RS2::EntityDimArc};
    for (std::size_t kind = 0; kind < expected.size(); ++kind) {
        CAPTURE(kind);
        RS_Graphic drawing;
        drawing.initForNewDocument();
        RS_DimensionData data;
        data.definitionPoint = {0, 3};
        data.middleOfText = {2, 3};
        data.text = QStringLiteral("cached");
        data.style = QStringLiteral("Standard");
        auto* dimension = makeSubtype(drawing, kind, data);
        REQUIRE(dimension);
        CHECK(dimension->rtti() == expected[kind]);
        drawing.addEntity(dimension);
        dimension->update();
        const auto childCount = dimension->count();
        const auto sourceText = dimension->getText();
        dimension->setDefinitionPoint({100, 200});
        drawing.select(QList<RS_Entity*>{dimension}, true);
        QList<RS_Entity*> selection{dimension};
        const auto copied = LC_CopyUtils::copy({1, 2}, selection, &drawing);
        CHECK(dimension->getDefinitionPoint() == RS_Vector(100, 200));
        CHECK(dimension->getText() == sourceText);
        CHECK(dimension->count() == childCount);
        auto* clipboard = RS_Clipboard::instance()->getGraphic();
        REQUIRE(clipboard);
        if (expected[kind] == RS2::EntityDimOrdinate) {
            // Current prepare/move path refuses a rendered ordinate dimension.
            CHECK(copied.empty());
            CHECK(clipboard->count() == 0);
            continue;
        }
        REQUIRE(copied.size() == 1);
        CHECK(copied.front() == dimension);
        REQUIRE(clipboard->count() == 1);
        auto* clone = dynamic_cast<RS_Dimension*>(clipboard->entityAt(0));
        REQUIRE(clone);
        CHECK(clone->rtti() == expected[kind]);
        CHECK(clone->getDefinitionPoint() == RS_Vector(99, 198));
        CHECK(clone->getText() == sourceText);
        CHECK(clone != dimension);
    }
}
