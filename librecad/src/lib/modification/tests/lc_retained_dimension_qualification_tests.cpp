/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// D.8: qualify retained copy/paste against every D.1 dimension class.

#include "lc_copy_insert_transform_fixture.h"

#include <catch2/catch_approx.hpp>
#include <limits>
#include <typeinfo>

#include "lc_dimarc.h"
#include "lc_offsetcurvetransform.h"
#include "lc_dimordinate.h"
#include "lc_dimstyle.h"
#include "lc_dimstyleslist.h"
#include "lc_filtertestsupport.h"
#include "lc_linetype.h"
#include "lc_sourcefonts.h"
#include "rs_dimangular.h"
#include "rs_dimaligned.h"
#include "rs_dimdiametric.h"
#include "rs_dimlinear.h"
#include "rs_dimradial.h"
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

RS_DimensionData staleData() {
    RS_DimensionData data;
    data.definitionPoint = {0, 3};
    data.middleOfText = {2, 3};
    data.text = QStringLiteral("cached");
    data.style = QStringLiteral("Standard");
    return data;
}

} // namespace

TEST_CASE("Selected aligned and linear copies keep a stale retained display",
          "[copy][paste][dimension][d8]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    for (const bool linear : {false, true}) {
        INFO("linear=" << linear);
        Drawing source;
        auto data = staleData();
        RS_Dimension* dimension = linear
            ? static_cast<RS_Dimension*>(new RS_DimLinear(&source.m_graphic, data, {{0, 0}, {10, 0}, 0, 0}))
            : static_cast<RS_Dimension*>(new RS_DimAligned(&source.m_graphic, data, {{0, 0}, {10, 0}}));
        source.m_graphic.addEntity(dimension);
        dimension->update();
        auto* label = firstLabel(*dimension);
        REQUIRE(label);
        const auto rendered = label->getText();
        dimension->setDefinitionPoint({100, 200});
        source.m_graphic.select(QList<RS_Entity*>{dimension}, true);
        QList<RS_Entity*> selection{dimension};
        REQUIRE(LC_CopyUtils::copy({1, 2}, selection, &source.m_graphic).size() == 1);
        auto* clipboard = RS_CLIPBOARD->getGraphic();
        REQUIRE(clipboard->count() == 1);
        auto* copied = dynamic_cast<RS_Dimension*>(clipboard->entityAt(0));
        REQUIRE(copied);
        CHECK(copied->getDefinitionPoint() == RS_Vector(99, 198));
        CHECK(copied->getText() == QStringLiteral("cached"));
        auto* copiedLabel = firstLabel(*copied);
        REQUIRE(copiedLabel);
        CHECK(copiedLabel->getText() == rendered);
        CHECK(copied->getMeasurement() == dimension->getMeasurement());
    }
}

TEST_CASE("Unsupported selected dimension classes stay outside retained copy",
          "[copy][dimension][d8]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    const std::vector<RS2::EntityType> expected{RS2::EntityDimAligned, RS2::EntityDimLinear,
        RS2::EntityDimAngular, RS2::EntityDimDiametric, RS2::EntityDimRadial,
        RS2::EntityDimOrdinate, RS2::EntityDimArc};
    for (std::size_t kind = 2; kind < expected.size(); ++kind) {
        CAPTURE(kind);
        Drawing source;
        auto* dimension = makeSubtype(source.m_graphic, kind, staleData());
        REQUIRE(dimension);
        CHECK(dimension->rtti() == expected[kind]);
        source.m_graphic.addEntity(dimension);
        dimension->update();
        auto* label = firstLabel(*dimension);
        const auto rendered = label ? label->getText() : QString();
        dimension->setDefinitionPoint({100, 200});
        source.m_graphic.select(QList<RS_Entity*>{dimension}, true);
        QList<RS_Entity*> selection{dimension};
        const auto copied = LC_CopyUtils::copy({1, 2}, selection, &source.m_graphic);
        auto* clipboard = RS_CLIPBOARD->getGraphic();
        REQUIRE(clipboard);
        if (expected[kind] == RS2::EntityDimOrdinate) {
            CHECK(copied.empty());
            CHECK(clipboard->count() == 0);
            continue;
        }
        REQUIRE(copied.size() == 1);
        REQUIRE(clipboard->count() == 1);
        auto* clone = dynamic_cast<RS_Dimension*>(clipboard->entityAt(0));
        REQUIRE(clone);
        CHECK(clone->rtti() == expected[kind]);
        CHECK(clone->getDefinitionPoint() == RS_Vector(99, 198));
        auto* cloneLabel = firstLabel(*clone);
        if (label && cloneLabel && !rendered.isEmpty()) {
            // Regeneration is not retained-cache support. A stale "cached"
            // label must not be treated as a qualified retained display.
            CHECK(clone->getText() == QStringLiteral("cached"));
        }
        CHECK_FALSE(dimension->cloneRetainedTransformedForCopy(
            {LC_OffsetCurveTransform::Step::move({-1, -2})}));
    }
}

TEST_CASE("Disabled INSERT caches admit only retained aligned and linear dimensions",
          "[copy][insert][dimension][d8]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    const std::vector<RS2::EntityType> expected{RS2::EntityDimAligned, RS2::EntityDimLinear,
        RS2::EntityDimAngular, RS2::EntityDimDiametric, RS2::EntityDimRadial,
        RS2::EntityDimOrdinate, RS2::EntityDimArc};
    for (std::size_t kind = 0; kind < expected.size(); ++kind) {
        CAPTURE(kind);
        Drawing source;
        source.addBlock("DimCache", [&](RS_Block& block) {
            auto* dimension = makeSubtype(block, kind, staleData());
            REQUIRE(dimension);
            block.addEntity(dimension);
            dimension->update();
        });
        auto* insert = source.addInsert("DimCache", {0, 0}, 0);
        insert->setUpdateEnabled(false);
        auto* sibling = new RS_Line(&source.m_graphic, {20, 0}, {21, 0});
        source.m_graphic.addEntity(sibling);
        source.m_graphic.select(QList<RS_Entity*>{insert, sibling}, true);
        QList<RS_Entity*> selection{insert, sibling};
        const auto copied = LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic);
        auto* clipboard = RS_CLIPBOARD->getGraphic();
        REQUIRE(clipboard);
        if (kind <= 1) {
            REQUIRE(copied.size() == 2);
            CHECK(clipboard->findBlock("DimCache"));
            continue;
        }
        REQUIRE(copied.size() == 1);
        CHECK(copied.front() == sibling);
        CHECK(clipboard->findBlock("DimCache") == nullptr);
        CHECK(clipboard->count() == 1);
        CHECK(clipboard->entityAt(0)->rtti() == RS2::EntityLine);
    }
}

TEST_CASE("A defined override linetype keeps a stale aligned display and hidden glyph",
          "[copy][paste][dimension][d8]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    auto* dash = new LC_LineType(QStringLiteral("CachedOnlyDash"));
    dash->pattern = {2.5, -1};
    REQUIRE(source.m_graphic.addLineType(dash));
    RS_DimensionData data;
    data.definitionPoint = {10, 3};
    data.middleOfText = {5, 3};
    data.text = QStringLiteral("<>");
    data.style = QStringLiteral("Standard");
    auto* dimension = new RS_DimAligned(&source.m_graphic, data, {{0, 0}, {10, 0}});
    LC_DimStyle style;
    style.dimensionLine()->setLineType(QStringLiteral("CachedOnlyDash"));
    dimension->setDimStyleOverride(&style);
    source.m_graphic.addEntity(dimension);
    dimension->update();
    auto* label = firstLabel(*dimension);
    REQUIRE(label);
    std::vector<RS_Insert*> glyphs;
    collectGlyphs(label, glyphs);
    REQUIRE(glyphs.size() >= 2);
    auto* hidden = glyphs.front();
    auto* visible = glyphs.back();
    hidden->setVisible(false);
    dimension->setExtensionPoint2({20, 0});
    const auto rendered = label->getText();
    source.copy({dimension}, {1, 2});
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    REQUIRE(clipboard->count() == 1);
    auto* copied = dynamic_cast<RS_DimAligned*>(clipboard->entityAt(0));
    REQUIRE(copied);
    CHECK(copied->getExtensionPoint2() == RS_Vector(19, -2));
    CHECK(copied->getMeasurement() == Catch::Approx(10.));
    auto* copiedLabel = firstLabel(*copied);
    REQUIRE(copiedLabel);
    CHECK(copiedLabel->getText() == rendered);
    CHECK(RS_MText::toPlainLine(copiedLabel->getText()).contains(QStringLiteral("10")));
    std::vector<RS_Insert*> copiedGlyphs;
    collectGlyphs(copiedLabel, copiedGlyphs);
    REQUIRE(copiedGlyphs.size() == glyphs.size());
    CHECK_FALSE(copiedGlyphs.front()->isVisible());
    CHECK(copiedGlyphs.back()->isVisible());
    CHECK(clipboard->findLineType(QStringLiteral("CachedOnlyDash")));
    CHECK_FALSE(hidden->isVisible());
    CHECK(visible->isVisible());
}

TEST_CASE("Custom arrow blocks refuse retained aligned copy without publishing",
          "[copy][dimension][d8]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    auto* named = new LC_DimStyle(QStringLiteral("Shop"));
    named->text()->setStyle(QStringLiteral("Standard"));
    named->arrowhead()->setSameBlockName(QStringLiteral("ShopArrow"));
    source.m_graphic.getDimStyleList()->addDimStyle(named);
    source.addBlock("ShopArrow", [](RS_Block& block) {
        block.addEntity(new RS_Line(&block, {0, 0}, {1, 0}));
    });
    RS_DimensionData data = staleData();
    data.style = QStringLiteral("Shop");
    data.text = QStringLiteral("<>");
    auto* dimension = new RS_DimAligned(&source.m_graphic, data, {{0, 0}, {10, 0}});
    source.m_graphic.addEntity(dimension);
    dimension->update();
    auto* sibling = new RS_Line(&source.m_graphic, {20, 0}, {21, 0});
    source.m_graphic.addEntity(sibling);
    source.m_graphic.select(QList<RS_Entity*>{dimension, sibling}, true);
    QList<RS_Entity*> selection{dimension, sibling};
    const auto copied = LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic);
    REQUIRE(copied.size() == 1);
    CHECK(copied.front() == sibling);
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    REQUIRE(clipboard->count() == 1);
    CHECK(clipboard->entityAt(0)->rtti() == RS2::EntityLine);
    CHECK(clipboard->findBlock(QStringLiteral("ShopArrow")) == nullptr);
}

TEST_CASE("Derived aligned and linear dimensions stay outside retained copy",
          "[copy][insert][dimension][d8]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    class DerivedAligned final : public RS_DimAligned {
    public:
        DerivedAligned(RS_EntityContainer* parent, const RS_DimensionData& data, const RS_DimAlignedData& extra)
            : RS_DimAligned(parent, data, extra) {}
    };
    class DerivedLinear final : public RS_DimLinear {
    public:
        DerivedLinear(RS_EntityContainer* parent, const RS_DimensionData& data, const RS_DimLinearData& extra)
            : RS_DimLinear(parent, data, extra) {}
    };

    {
        Drawing source;
        auto* aligned = new DerivedAligned(&source.m_graphic, staleData(), {{0, 0}, {10, 0}});
        source.m_graphic.addEntity(aligned);
        aligned->update();
        aligned->setDefinitionPoint({100, 200});
        CHECK(aligned->rtti() == RS2::EntityDimAligned);
        CHECK_FALSE(aligned->cloneRetainedTransformedForCopy(
            {LC_OffsetCurveTransform::Step::move({-1, -2})}));
        source.m_graphic.select(QList<RS_Entity*>{aligned}, true);
        QList<RS_Entity*> selection{aligned};
        const auto copied = LC_CopyUtils::copy({1, 2}, selection, &source.m_graphic);
        auto* clipboard = RS_CLIPBOARD->getGraphic();
        REQUIRE(clipboard);
        // Selected derived roots currently copy through the ordinary path and
        // slice to exact RS_DimAligned. That clone is not retained-cache support.
        REQUIRE(copied.size() == 1);
        REQUIRE(clipboard->count() == 1);
        auto* clone = dynamic_cast<RS_Dimension*>(clipboard->entityAt(0));
        REQUIRE(clone);
        CHECK(clone->rtti() == RS2::EntityDimAligned);
        CHECK(typeid(*clone) == typeid(RS_DimAligned));
        CHECK(aligned->getDefinitionPoint() == RS_Vector(100, 200));
    }

    {
        Drawing source;
        auto* linear = new DerivedLinear(&source.m_graphic, staleData(), {{0, 0}, {10, 0}, 0, 0});
        source.m_graphic.addEntity(linear);
        linear->update();
        linear->setDefinitionPoint({100, 200});
        CHECK(linear->rtti() == RS2::EntityDimLinear);
        CHECK_FALSE(linear->cloneRetainedTransformedForCopy(
            {LC_OffsetCurveTransform::Step::move({-1, -2})}));
        source.m_graphic.select(QList<RS_Entity*>{linear}, true);
        QList<RS_Entity*> selection{linear};
        const auto copied = LC_CopyUtils::copy({1, 2}, selection, &source.m_graphic);
        auto* clipboard = RS_CLIPBOARD->getGraphic();
        REQUIRE(clipboard);
        REQUIRE(copied.size() == 1);
        REQUIRE(clipboard->count() == 1);
        auto* clone = dynamic_cast<RS_Dimension*>(clipboard->entityAt(0));
        REQUIRE(clone);
        CHECK(clone->rtti() == RS2::EntityDimLinear);
        CHECK(typeid(*clone) == typeid(RS_DimLinear));
        CHECK(linear->getDefinitionPoint() == RS_Vector(100, 200));
    }

    for (const bool linear : {false, true}) {
        CAPTURE(linear);
        Drawing source;
        source.addBlock("DerivedCache", [&](RS_Block& block) {
            RS_Dimension* dimension = linear
                ? static_cast<RS_Dimension*>(new DerivedLinear(&block, staleData(), {{0, 0}, {10, 0}, 0, 0}))
                : static_cast<RS_Dimension*>(new DerivedAligned(&block, staleData(), {{0, 0}, {10, 0}}));
            block.addEntity(dimension);
            dimension->update();
        });
        auto* insert = source.addInsert("DerivedCache", {0, 0}, 0);
        insert->setUpdateEnabled(false);
        REQUIRE(insert->count() == 1);
        auto* cached = insert->entityAt(0);
        REQUIRE(cached);
        // INSERT update clones the derived block child through RS_DimAligned
        // or RS_DimLinear::clone(), which slices to the exact base type.
        if (linear) CHECK(typeid(*cached) == typeid(RS_DimLinear));
        else CHECK(typeid(*cached) == typeid(RS_DimAligned));
        auto* block = source.m_graphic.findBlock("DerivedCache");
        REQUIRE(block);
        REQUIRE(block->count() == 1);
        auto* defined = block->entityAt(0);
        REQUIRE(defined);
        if (linear) CHECK(typeid(*defined) == typeid(DerivedLinear));
        else CHECK(typeid(*defined) == typeid(DerivedAligned));
        auto* sibling = new RS_Line(&source.m_graphic, {20, 0}, {21, 0});
        source.m_graphic.addEntity(sibling);
        source.m_graphic.select(QList<RS_Entity*>{insert, sibling}, true);
        QList<RS_Entity*> selection{insert, sibling};
        const auto copied = LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic);
        // The sliced cache is admitted as exact aligned/linear. That does not
        // qualify retained copy of the derived subclass that remains in the block.
        REQUIRE(copied.size() == 2);
        auto* clipboard = RS_CLIPBOARD->getGraphic();
        REQUIRE(clipboard);
        CHECK(clipboard->findBlock("DerivedCache"));
        CHECK(clipboard->count() == 2);
    }
}

TEST_CASE("Retained aligned copy refuses nonuniform, shear, singular and nonfinite transforms",
          "[copy][dimension][d8]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    auto* dimension = new RS_DimAligned(&source.m_graphic, staleData(), {{0, 0}, {10, 0}});
    source.m_graphic.addEntity(dimension);
    dimension->update();
    dimension->setDefinitionPoint({100, 200});
    CHECK_FALSE(dimension->cloneRetainedTransformedForCopy(
        {LC_OffsetCurveTransform::Step::scale({0, 0}, {2, 1})}));
    CHECK_FALSE(dimension->cloneRetainedTransformedForCopy(
        {LC_OffsetCurveTransform::Step::shear(0.2)}));
    CHECK_FALSE(dimension->cloneRetainedTransformedForCopy(
        {LC_OffsetCurveTransform::Step::scale({0, 0}, {0, 0})}));
    CHECK_FALSE(dimension->cloneRetainedTransformedForCopy(
        {LC_OffsetCurveTransform::Step::rotate({0, 0}, std::numeric_limits<double>::quiet_NaN())}));
    CHECK(dimension->getDefinitionPoint() == RS_Vector(100, 200));
}
