/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// D.6: retained aligned/linear copy and paste, including disabled INSERT caches.

#include "lc_copy_insert_transform_fixture.h"

#include "lc_dimstyle.h"
#include "lc_filtertestsupport.h"
#include "lc_dimstyleslist.h"
#include "lc_sourcefonts.h"
#include "rs_dimaligned.h"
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

RS_Line* firstLine(RS_EntityContainer& container) {
    for (auto* child : container) {
        if (auto* line = dynamic_cast<RS_Line*>(child)) return line;
    }
    return nullptr;
}

RS_DimAligned* addAligned(RS_EntityContainer& parent, const RS_Vector& a, const RS_Vector& b,
                          const RS_Vector& definition, const QString& style = QStringLiteral("Standard")) {
    RS_DimensionData data;
    data.definitionPoint = definition;
    data.middleOfText = {(a.x + b.x) / 2., definition.y};
    data.style = style;
    data.text = QStringLiteral("<>");
    auto* dimension = new RS_DimAligned(&parent, data, {a, b});
    parent.addEntity(dimension);
    dimension->update();
    return dimension;
}

RS_DimLinear* addLinear(RS_EntityContainer& parent) {
    RS_DimensionData data;
    data.definitionPoint = {0, 3};
    data.middleOfText = {5, 3};
    data.style = QStringLiteral("Standard");
    data.text = QStringLiteral("<>");
    auto* dimension = new RS_DimLinear(&parent, data, {{0, 0}, {10, 0}, 0., 0.});
    parent.addEntity(dimension);
    dimension->update();
    return dimension;
}

void checkRetainedChildren(const RS_Dimension& source, const RS_Dimension& copy, const RS_Vector& offset) {
    REQUIRE(copy.count() == source.count());
    const auto* sourceLine = firstLine(const_cast<RS_Dimension&>(source));
    const auto* copyLine = firstLine(const_cast<RS_Dimension&>(copy));
    REQUIRE(sourceLine);
    REQUIRE(copyLine);
    CHECK(near(copyLine->getStartpoint().x, sourceLine->getStartpoint().x + offset.x));
    CHECK(near(copyLine->getStartpoint().y, sourceLine->getStartpoint().y + offset.y));
    CHECK(near(copyLine->getEndpoint().x, sourceLine->getEndpoint().x + offset.x));
    CHECK(near(copyLine->getEndpoint().y, sourceLine->getEndpoint().y + offset.y));
    const auto* sourceLabel = firstLabel(const_cast<RS_Dimension&>(source));
    const auto* copyLabel = firstLabel(const_cast<RS_Dimension&>(copy));
    REQUIRE(sourceLabel);
    REQUIRE(copyLabel);
    CHECK(near(copyLabel->getInsertionPoint().x, sourceLabel->getInsertionPoint().x + offset.x));
    CHECK(near(copyLabel->getInsertionPoint().y, sourceLabel->getInsertionPoint().y + offset.y));
    CHECK(copyLabel->getText() == sourceLabel->getText());
}

} // namespace

TEST_CASE("Copy and paste keep a stale aligned dimension display",
          "[copy][paste][dimension][d6]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    auto* dimension = addAligned(source.m_graphic, {0, 0}, {10, 0}, {0, 3});
    REQUIRE(dimension->count() > 0);
    const auto staleDefinition = RS_Vector{100, 200};
    dimension->setDefinitionPoint(staleDefinition);
    const RS_Vector ref{2, 1};
    source.m_graphic.select(QList<RS_Entity*>{dimension}, true);
    QList<RS_Entity*> selection{dimension};
    REQUIRE(LC_CopyUtils::copy(ref, selection, &source.m_graphic).size() == 1);
    CHECK(dimension->getFlag(RS2::FlagSelected));

    auto* clipboard = RS_CLIPBOARD->getGraphic();
    REQUIRE(clipboard);
    REQUIRE(clipboard->count() == 1);
    auto* copied = dynamic_cast<RS_DimAligned*>(clipboard->entityAt(0));
    REQUIRE(copied);
    CHECK(copied->getDefinitionPoint() == staleDefinition - ref);
    checkRetainedChildren(*dimension, *copied, -ref);
    CHECK(copied->getLayer() != nullptr);
    CHECK(copied->getLayer()->getName() == dimension->getLayer()->getName());

    Drawing destination;
    destination.paste(LC_CopyUtils::RS_PasteData({5, 7}, 2.0, M_PI_2));
    REQUIRE(destination.live(RS2::EntityDimAligned).size() == 1);
    auto* pasted = static_cast<RS_DimAligned*>(destination.live(RS2::EntityDimAligned).front());
    CHECK(pasted->count() == dimension->count());
    destination.m_graphic.select(QList<RS_Entity*>{pasted}, true);
    CHECK(pasted->getFlag(RS2::FlagSelected));
    CHECK(pasted->getMin().valid);
    CHECK(pasted->getMax().valid);
    REQUIRE(destination.m_graphic.undo());
    CHECK(destination.live(RS2::EntityDimAligned).empty());
    REQUIRE(destination.m_graphic.redo());
    CHECK(destination.live(RS2::EntityDimAligned).size() == 1);
}

TEST_CASE("Linear dimension copy survives source and clipboard close",
          "[copy][paste][dimension][d6]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    RS_Vector copiedStart;
    RS_Vector copiedEnd;
    QString label;
    {
        Drawing source;
        auto* dimension = addLinear(source.m_graphic);
        REQUIRE(firstLine(*dimension));
        source.copy({dimension}, {0, 0});
        auto* clipboard = RS_CLIPBOARD->getGraphic();
        REQUIRE(clipboard->count() == 1);
        auto* copied = dynamic_cast<RS_DimLinear*>(clipboard->entityAt(0));
        REQUIRE(copied);
        REQUIRE(firstLine(*copied));
        copiedStart = firstLine(*copied)->getStartpoint();
        copiedEnd = firstLine(*copied)->getEndpoint();
        REQUIRE(firstLabel(*copied));
        label = firstLabel(*copied)->getText();
        Drawing destination;
        destination.paste(LC_CopyUtils::RS_PasteData({4, 8}));
        REQUIRE(destination.live(RS2::EntityDimLinear).size() == 1);
        auto* pasted = static_cast<RS_DimLinear*>(destination.live(RS2::EntityDimLinear).front());
        REQUIRE(firstLine(*pasted));
        CHECK(near(firstLine(*pasted)->getStartpoint().x, copiedStart.x + 4));
        CHECK(near(firstLine(*pasted)->getStartpoint().y, copiedStart.y + 8));
        CHECK(firstLabel(*pasted));
        CHECK(firstLabel(*pasted)->getText() == label);
        CHECK(pasted->getGraphic() == &destination.m_graphic);
    }
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    REQUIRE(clipboard);
    REQUIRE(clipboard->count() == 1);
    auto* copied = dynamic_cast<RS_DimLinear*>(clipboard->entityAt(0));
    REQUIRE(copied);
    REQUIRE(firstLine(*copied));
    CHECK(firstLine(*copied)->getStartpoint() == copiedStart);
    CHECK(firstLine(*copied)->getEndpoint() == copiedEnd);
    RS_CLIPBOARD->clear();
}

TEST_CASE("Disabled INSERT copy retains a nested stale dimension cache",
          "[copy][paste][insert][dimension][d6]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    for (const bool disabled : {false, true}) {
        INFO("disabled=" << disabled);
        Drawing source;
        RS_DimAligned* nested = nullptr;
        source.addBlock("DimCache", [&](RS_Block& block) {
            nested = addAligned(block, {0, 0}, {10, 0}, {0, 3});
        });
        REQUIRE(nested);
        nested->setDefinitionPoint({40, 50});
        auto* insert = source.addInsert("DimCache", {5, 4}, 0);
        REQUIRE(insert->count() > 0);
        auto* cached = dynamic_cast<RS_DimAligned*>(insert->entityAt(0));
        REQUIRE(cached);
        const auto cachedCount = cached->count();
        REQUIRE(cachedCount > 0);
        if (disabled) insert->setUpdateEnabled(false);
        nested->update();
        source.copy({insert}, {1, 1});
        auto* clipboard = RS_CLIPBOARD->getGraphic();
        REQUIRE(clipboard->count() == 1);
        auto* copiedInsert = dynamic_cast<RS_Insert*>(clipboard->entityAt(0));
        REQUIRE(copiedInsert);
        CHECK(copiedInsert->isUpdateEnabled() == !disabled);
        REQUIRE(copiedInsert->count() > 0);
        auto* copiedDim = dynamic_cast<RS_DimAligned*>(copiedInsert->entityAt(0));
        REQUIRE(copiedDim);
        CHECK(copiedDim->count() == cachedCount);
        if (disabled) {
            CHECK(copiedDim->getDefinitionPoint() == RS_Vector{44, 53});
        }
        CHECK(clipboard->findBlock("DimCache") != nullptr);
    }
}

TEST_CASE("Array INSERT paste keeps retained linear dimensions and unit scale",
          "[copy][paste][insert][dimension][units][d6]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    source.m_graphic.setUnit(RS2::Inch);
    source.addBlock("LinearCache", [](RS_Block& block) {
        addLinear(block);
    });
    auto* insert = source.addInsert("LinearCache", {2, 2}, 0, {1, 1}, 2, 1, {12, 0});
    REQUIRE(insert->count() == 2);
    insert->setUpdateEnabled(false);
    source.copy({insert}, {2, 2});

    Drawing destination;
    destination.m_graphic.setUnit(RS2::Millimeter);
    destination.paste(LC_CopyUtils::RS_PasteData({10, 20}, 1.0, 0.0));
    REQUIRE(destination.live(RS2::EntityInsert).size() == 1);
    auto* pasted = static_cast<RS_Insert*>(destination.live(RS2::EntityInsert).front());
    CHECK(pasted->getCols() == 2);
    CHECK_FALSE(pasted->isUpdateEnabled());
    CHECK(near(pasted->getScale().x, 25.4));
    REQUIRE(pasted->count() == 2);
    CHECK(dynamic_cast<RS_DimLinear*>(pasted->entityAt(0)) != nullptr);
    CHECK(destination.m_graphic.findBlock("LinearCache") != nullptr);
}

TEST_CASE("Mirrored INSERT copy keeps a retained aligned dimension",
          "[copy][paste][insert][dimension][d6]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    source.addBlock("MirrorDim", [](RS_Block& block) {
        addAligned(block, {0, 0}, {8, 0}, {0, 2});
    });
    auto* insert = source.addInsert("MirrorDim", {3, 1}, 0, {-1, 1});
    REQUIRE(insert->count() > 0);
    insert->setUpdateEnabled(false);
    source.copy({insert}, {0, 0});
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    REQUIRE(clipboard->count() == 1);
    auto* copied = dynamic_cast<RS_Insert*>(clipboard->entityAt(0));
    REQUIRE(copied);
    CHECK(copied->getScale().x < 0);
    REQUIRE(copied->count() > 0);
    CHECK(dynamic_cast<RS_DimAligned*>(copied->entityAt(0)) != nullptr);
}

TEST_CASE("Named dimension styles publish unless the destination already owns the name",
          "[copy][paste][dimension][d6]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    auto* named = new LC_DimStyle(QStringLiteral("Shop"));
    named->text()->setStyle(QStringLiteral("Standard"));
    source.m_graphic.getDimStyleList()->addDimStyle(named);
    auto* dimension = addAligned(source.m_graphic, {0, 0}, {10, 0}, {0, 3}, QStringLiteral("Shop"));
    source.copy({dimension}, {0, 0});
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    REQUIRE(clipboard->getDimStyleList()->findByName(QStringLiteral("Shop")));

    Drawing destination;
    auto* existing = new LC_DimStyle(QStringLiteral("Shop"));
    existing->text()->setHeight(9.0);
    destination.m_graphic.getDimStyleList()->addDimStyle(existing);
    destination.paste(LC_CopyUtils::RS_PasteData({0, 0}));
    auto* kept = destination.m_graphic.getDimStyleList()->findByName(QStringLiteral("Shop"));
    REQUIRE(kept);
    CHECK(kept == existing);
    CHECK(kept->text()->height() == 9.0);
}

TEST_CASE("Disabled radial cache refuses copy and a later line still copies",
          "[copy][insert][dimension][d6]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    source.addBlock("RadialCache", [](RS_Block& block) {
        RS_DimensionData data;
        data.definitionPoint = {5, 0};
        data.style = QStringLiteral("Standard");
        auto* radial = new RS_DimRadial(&block, data, {{0, 0}, 5.});
        block.addEntity(radial);
        radial->update();
    });
    auto* insert = source.addInsert("RadialCache", {0, 0}, 0);
    insert->setUpdateEnabled(false);
    auto* sibling = new RS_Line(&source.m_graphic, {20, 0}, {21, 0});
    source.m_graphic.addEntity(sibling);
    source.m_graphic.select(QList<RS_Entity*>{insert, sibling}, true);
    QList<RS_Entity*> selection{insert, sibling};
    const auto copied = LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic);
    REQUIRE(copied.size() == 1);
    CHECK(copied.front() == sibling);
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    REQUIRE(clipboard->count() == 1);
    CHECK(clipboard->entityAt(0)->rtti() == RS2::EntityLine);
    CHECK(clipboard->findBlock("RadialCache") == nullptr);
}

TEST_CASE("Unresolved dimension resources refuse copy and paste without publication",
          "[copy][paste][dimension][d6]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    RS_DimensionData data;
    data.definitionPoint = {0, 3};
    data.middleOfText = {5, 3};
    data.style = QStringLiteral("Standard");
    data.text = QStringLiteral("<>");
    data.m_dimStyleOverride = std::make_unique<LC_DimStyle>();
    data.m_dimStyleOverride->arrowhead()->setSameBlockName(QStringLiteral("MissingArrow"));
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
    CHECK(dimension->getDimStyleOverride()->arrowhead()->sameBlockName() == QStringLiteral("MissingArrow"));
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    REQUIRE(clipboard);
    REQUIRE(clipboard->count() == 1);
    CHECK(clipboard->entityAt(0)->rtti() == RS2::EntityLine);
    CHECK(clipboard->findBlock(QStringLiteral("MissingArrow")) == nullptr);
    CHECK(clipboard->getDimStyleList()->findByName(QStringLiteral("MissingArrow")) == nullptr);

    clipboard->clear();
    clipboard->initForNewDocument();
    data.m_dimStyleOverride = std::make_unique<LC_DimStyle>();
    data.m_dimStyleOverride->arrowhead()->setSameBlockName(QStringLiteral("MissingArrow"));
    auto* pastedSource = new RS_DimAligned(clipboard, data, {{0, 0}, {10, 0}});
    clipboard->addEntity(pastedSource);
    pastedSource->update();
    Drawing destination;
    const auto destStyles = destination.m_graphic.getDimStyleList()->size();
    const auto destBlocks = destination.m_graphic.countBlocks();
    destination.paste(LC_CopyUtils::RS_PasteData({0, 0}));
    CHECK(destination.live(RS2::EntityDimAligned).empty());
    CHECK(destination.m_graphic.getDimStyleList()->size() == destStyles);
    CHECK(destination.m_graphic.countBlocks() == destBlocks);
    CHECK(destination.m_graphic.findBlock(QStringLiteral("MissingArrow")) == nullptr);
}

TEST_CASE("A later copy does not keep dimension styles from the previous clipboard",
          "[copy][dimension][d6]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing first;
    auto* named = new LC_DimStyle(QStringLiteral("Shop"));
    named->text()->setStyle(QStringLiteral("Standard"));
    first.m_graphic.getDimStyleList()->addDimStyle(named);
    auto* shop = addAligned(first.m_graphic, {0, 0}, {10, 0}, {0, 3}, QStringLiteral("Shop"));
    first.copy({shop}, {0, 0});
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    REQUIRE(clipboard->getDimStyleList()->findByName(QStringLiteral("Shop")));

    Drawing second;
    auto* line = new RS_Line(&second.m_graphic, {0, 0}, {1, 0});
    second.m_graphic.addEntity(line);
    second.copy({line}, {0, 0});
    REQUIRE(clipboard->count() == 1);
    CHECK(clipboard->entityAt(0)->rtti() == RS2::EntityLine);
    CHECK(clipboard->getDimStyleList()->findByName(QStringLiteral("Shop")) == nullptr);
}

TEST_CASE("Selected radial dimensions still copy by regeneration",
          "[copy][dimension][d6]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    RS_DimensionData data;
    data.definitionPoint = {5, 0};
    data.style = QStringLiteral("Standard");
    auto* radial = new RS_DimRadial(&source.m_graphic, data, {{0, 0}, 5.});
    source.m_graphic.addEntity(radial);
    radial->update();
    source.copy({radial}, {1, 0});
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    REQUIRE(clipboard->count() == 1);
    CHECK(clipboard->entityAt(0)->rtti() == RS2::EntityDimRadial);
}
