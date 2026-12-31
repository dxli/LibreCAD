/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */

#include <catch2/catch_test_macros.hpp>

#include <memory>

#include "lc_dimstyle.h"
#include "lc_dimstyleslist.h"
#include "lc_filtertestsupport.h"
#include "lc_linetype.h"
#include "lc_retaineddimensionresources.h"
#include "lc_sourcefonts.h"
#include "lc_textstyle.h"
#include "rs_block.h"
#include "rs_dimaligned.h"
#include "rs_dimlinear.h"
#include "rs_graphic.h"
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

LC_LineType* addDash(RS_Graphic& graphic, const QString& name) {
    auto* dash = new LC_LineType(name);
    dash->pattern = {2.5, -1.0};
    return graphic.addLineType(dash);
}
}

TEST_CASE("Retained dimension resources snapshot styles, pens and reflow after source destruction",
          "[text-source][dimension][resources][d5]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::SourceFonts fonts;

    LC_RetainedDimensionResources::Snapshot snapshot;
    QString resolvedName;
    QString rawLineType;
    RS_DimensionData data;
    {
        RS_Graphic graphic;
        graphic.initForNewDocument();
        auto* named = new LC_DimStyle(QStringLiteral("Shop"));
        named->text()->setStyle(QStringLiteral("Standard"));
        named->dimensionLine()->setLineType(QStringLiteral("ShopDash"));
        graphic.getDimStyleList()->addDimStyle(named);
        REQUIRE(addDash(graphic, QStringLiteral("ShopDash")));
        REQUIRE(addDash(graphic, QStringLiteral("OverrideDash")));
        auto* textStyle = new LC_TextStyle();
        textStyle->setName(QStringLiteral("ShopFace"));
        textStyle->setFontName(QStringLiteral("standard"));
        graphic.getTextStyleList()->addStyle(textStyle);
        named->text()->setStyle(QStringLiteral("ShopFace"));

        auto* layer = new RS_Layer(QStringLiteral("DimLayer"));
        graphic.addLayer(layer);
        auto* arrow = new RS_Block(&graphic, RS_BlockData(QStringLiteral("ShopArrow"), {0., 0.}, false));
        arrow->addEntity(new RS_Line(arrow, {0., 0.}, {1., 0.}));
        REQUIRE(graphic.addBlock(arrow, false));

        data.definitionPoint = {0, 3};
        data.middleOfText = {5, 3};
        data.style = QStringLiteral("Shop");
        data.text = QStringLiteral("<>");
        data.m_dimStyleOverride = std::make_unique<LC_DimStyle>();
        data.m_dimStyleOverride->extensionLine()->setLineTypeFirst(QStringLiteral("OverrideDash"));
        data.m_dimStyleOverride->arrowhead()->setSameBlockName(QStringLiteral("ShopArrow"));
        RS_DimAligned source(&graphic, data, {{0, 0}, {10, 0}});
        source.setLayer(layer);
        source.update();
        REQUIRE(source.count() > 0);
        source.setDefinitionPoint({100, 200});

        const auto destStyles = graphic.getDimStyleList()->size();
        snapshot = LC_RetainedDimensionResources::stage(source, graphic);
        CHECK(snapshot.refusal == LC_RetainedDimensionResources::Refusal::None);
        REQUIRE(snapshot);
        CHECK(graphic.getDimStyleList()->size() == destStyles);
        CHECK(snapshot.requestedStyle == QStringLiteral("Shop"));
        CHECK(snapshot.resolvedStyleName == QStringLiteral("Shop"));
        CHECK(snapshot.rawOverride.firstExtensionLineType == QStringLiteral("OverrideDash"));
        CHECK(snapshot.rawResolved.dimensionLineType == QStringLiteral("ShopDash"));
        REQUIRE(snapshot.graphic->getDimStyleList()->findByName(QStringLiteral("Shop")));
        REQUIRE(snapshot.graphic->getLineTypeList().find(QStringLiteral("ShopDash")));
        REQUIRE(snapshot.graphic->getLineTypeList().find(QStringLiteral("OverrideDash")));
        REQUIRE(snapshot.graphic->getLayerList()->find(QStringLiteral("DimLayer")));
        REQUIRE(snapshot.graphic->getBlockList()->find(QStringLiteral("ShopArrow")));
        REQUIRE(snapshot.graphic->getTextStyleList()->find(QStringLiteral("ShopFace")));
        resolvedName = snapshot.resolvedStyleName;
        rawLineType = snapshot.rawResolved.dimensionLineType;
        CHECK(source.getDefinitionPoint() == RS_Vector(100, 200));
    }

    REQUIRE(snapshot);
    CHECK(snapshot.graphic->getDimStyleList()->findByName(resolvedName));
    CHECK(snapshot.graphic->getLineTypeList().find(rawLineType));
    data.m_dimStyleOverride = std::make_unique<LC_DimStyle>();
    data.m_dimStyleOverride->extensionLine()->setLineTypeFirst(QStringLiteral("OverrideDash"));
    data.m_dimStyleOverride->arrowhead()->setSameBlockName(QStringLiteral("ShopArrow"));
    RS_DimAligned reflow(snapshot.graphic.get(), data, {{0, 0}, {10, 0}});
    reflow.setLayer(snapshot.graphic->getLayerList()->find(QStringLiteral("DimLayer")));
    reflow.update();
    REQUIRE(reflow.count() > 0);
    auto* label = firstLabel(reflow);
    REQUIRE(label);
    CHECK(label->getStyle() == QStringLiteral("ShopFace"));
    bool sawOverride = false;
    for (auto* child : reflow) {
        if (child && child->getPen(false).getLineTypeName() == QStringLiteral("OverrideDash"))
            sawOverride = true;
    }
    CHECK(sawOverride);
}

TEST_CASE("Retained dimension resource snapshot follows fallback, subtype and destination lookup",
          "[text-source][dimension][resources][d5]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::SourceFonts fonts;

    RS_Graphic sourceGraphic;
    sourceGraphic.initForNewDocument();
    auto* linear = new LC_DimStyle(QStringLiteral("Shop$0"));
    linear->dimensionLine()->setLineType(QStringLiteral("LinearDash"));
    sourceGraphic.getDimStyleList()->addDimStyle(linear);
    REQUIRE(addDash(sourceGraphic, QStringLiteral("LinearDash")));

    RS_DimensionData data;
    data.definitionPoint = {0, 3};
    data.middleOfText = {5, 3};
    data.style = QStringLiteral("Shop");
    data.text = QStringLiteral("<>");
    RS_DimAligned aligned(&sourceGraphic, data, {{0, 0}, {10, 0}});
    aligned.setLayer(static_cast<RS_Layer*>(nullptr));
    aligned.update();
    auto subtype = LC_RetainedDimensionResources::stage(aligned, sourceGraphic);
    CHECK(subtype.refusal == LC_RetainedDimensionResources::Refusal::None);
    REQUIRE(subtype);
    CHECK(subtype.resolvedStyleName == QStringLiteral("Shop$0"));

    RS_DimLinear missing(&sourceGraphic, data, {{0, 0}, {10, 0}, 0., 0.});
    missing.setStyle(QStringLiteral("MissingFace"));
    missing.setLayer(static_cast<RS_Layer*>(nullptr));
    missing.update();
    auto fallback = LC_RetainedDimensionResources::stage(missing, sourceGraphic);
    REQUIRE(fallback);
    CHECK_FALSE(fallback.resolvedStyleName.isEmpty());

    RS_Graphic destination;
    destination.initForNewDocument();
    auto* destLinear = new LC_DimStyle(QStringLiteral("Shop$0"));
    destLinear->dimensionLine()->setLineType(QStringLiteral("DestDash"));
    destination.getDimStyleList()->addDimStyle(destLinear);
    REQUIRE(addDash(destination, QStringLiteral("DestDash")));
    const int destStyleCount = destination.getDimStyleList()->size();
    auto collided = LC_RetainedDimensionResources::stage(aligned, sourceGraphic, &destination);
    CHECK(collided.refusal == LC_RetainedDimensionResources::Refusal::None);
    REQUIRE(collided);
    CHECK(destination.getDimStyleList()->size() == destStyleCount);
    CHECK(collided.rawResolved.dimensionLineType == QStringLiteral("DestDash"));
    CHECK_FALSE(collided.destinationWinningNames.empty());

    const QString nfc = QStringLiteral("Caf\u00e9");
    const QString nfd = nfc.normalized(QString::NormalizationForm_D);
    auto* nfdStyle = new LC_DimStyle(nfd + QStringLiteral("$0"));
    sourceGraphic.getDimStyleList()->addDimStyle(nfdStyle);
    RS_DimLinear linearDim(&sourceGraphic, data, {{0, 0}, {10, 0}, 0., 0.});
    linearDim.setStyle(nfc);
    linearDim.setLayer(static_cast<RS_Layer*>(nullptr));
    linearDim.update();
    auto normalized = LC_RetainedDimensionResources::stage(linearDim, sourceGraphic);
    REQUIRE(normalized);
    CHECK(normalized.graphic->getDimStyleList()->findByName(nfc + QStringLiteral("$0")));
}

TEST_CASE("Retained dimension resource snapshot refuses unresolved names and exhausted budgets",
          "[text-source][dimension][resources][d5]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::SourceFonts fonts;

    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_DimensionData data;
    data.definitionPoint = {0, 3};
    data.middleOfText = {5, 3};
    data.style = QStringLiteral("Standard");
    data.text = QStringLiteral("<>");
    data.m_dimStyleOverride = std::make_unique<LC_DimStyle>();
    data.m_dimStyleOverride->arrowhead()->setSameBlockName(QStringLiteral("MissingArrow"));
    RS_DimAligned source(&graphic, data, {{0, 0}, {10, 0}});
    source.setLayer(static_cast<RS_Layer*>(nullptr));
    source.update();
    auto missing = LC_RetainedDimensionResources::stage(source, graphic);
    CHECK_FALSE(missing);
    CHECK(missing.refusal == LC_RetainedDimensionResources::Refusal::Unresolved);
    CHECK(source.getDimStyleOverride()->arrowhead()->sameBlockName() == QStringLiteral("MissingArrow"));

    data.m_dimStyleOverride.reset();
    RS_DimAligned limited(&graphic, data, {{0, 0}, {10, 0}});
    limited.setLayer(static_cast<RS_Layer*>(nullptr));
    limited.update();
    LC_RetainedDimensionResources::Budget budget;
    budget.nodes = 0;
    auto unlimited = LC_RetainedDimensionResources::stage(limited, graphic);
    CHECK(unlimited.refusal == LC_RetainedDimensionResources::Refusal::None);
    REQUIRE(unlimited);
    auto refused = LC_RetainedDimensionResources::stage(limited, graphic, nullptr, budget);
    CHECK_FALSE(refused);
    CHECK(refused.refusal == LC_RetainedDimensionResources::Refusal::Limit);
    CHECK(budget.nodes == 0);

    auto* host = new RS_Block(&graphic, RS_BlockData(QStringLiteral("Host"), {0., 0.}, false));
    REQUIRE(graphic.addBlock(host, false));
    auto* nested = new RS_DimAligned(host, data, {{0, 0}, {10, 0}});
    nested->setLayer(static_cast<RS_Layer*>(nullptr));
    host->addEntity(nested);
    nested->update();
    auto external = LC_RetainedDimensionResources::stage(*nested, graphic);
    CHECK(external.refusal == LC_RetainedDimensionResources::Refusal::None);
    REQUIRE(external);

    auto* clash = new LC_DimStyle(QStringLiteral("shop$0"));
    clash->dimensionLine()->setLineType(QStringLiteral("ClashDash"));
    graphic.getDimStyleList()->addDimStyle(clash);
    REQUIRE(addDash(graphic, QStringLiteral("ClashDash")));
    auto* shop = new LC_DimStyle(QStringLiteral("Shop$0"));
    shop->dimensionLine()->setLineType(QStringLiteral("ShopDash"));
    graphic.getDimStyleList()->addDimStyle(shop);
    REQUIRE(addDash(graphic, QStringLiteral("ShopDash")));
    RS_DimLinear collapsed(&graphic, data, {{0, 0}, {10, 0}, 0., 0.});
    collapsed.setStyle(QStringLiteral("Shop"));
    collapsed.setLayer(static_cast<RS_Layer*>(nullptr));
    collapsed.update();
    auto collision = LC_RetainedDimensionResources::stage(collapsed, graphic);
    CHECK_FALSE(collision);
    CHECK(collision.refusal == LC_RetainedDimensionResources::Refusal::Collision);
}
