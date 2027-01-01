/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// D.7: retained dimension publication, conservative table guard and lifetimes.

#include "lc_copy_insert_transform_fixture.h"

#include "lc_copypublicationfault.h"
#include "lc_dimstyle.h"
#include "lc_dimstyleslist.h"
#include "lc_filtertestsupport.h"
#include "lc_linetype.h"
#include "lc_sourcefonts.h"
#include "lc_textstyle.h"
#include "lc_textstylelist.h"
#include "rs_block.h"
#include "rs_dimaligned.h"
#include "rs_layer.h"
#include "rs_layerlistlistener.h"

namespace {

RS_DimAligned* addAligned(RS_EntityContainer& parent, const QString& style = QStringLiteral("Standard")) {
    RS_DimensionData data;
    data.definitionPoint = {0, 3};
    data.middleOfText = {5, 3};
    data.style = style;
    data.text = QStringLiteral("<>");
    auto* dimension = new RS_DimAligned(&parent, data, {{0, 0}, {10, 0}});
    parent.addEntity(dimension);
    dimension->update();
    return dimension;
}

class LayerHoldListener final : public RS_LayerListListener {
public:
    RS_Layer* held = nullptr;
    QString heldName;
    void layerAdded(RS_Layer* layer) override {
        if (layer && held == nullptr) {
            held = layer;
            heldName = layer->getName();
        }
    }
};

class LayerRemoveOtherListener final : public RS_LayerListListener {
public:
    RS_Graphic* graphic = nullptr;
    QString keepName;
    QString removeName;
    void layerAdded(RS_Layer* layer) override {
        if (!graphic || !layer || keepName.isEmpty() || removeName.isEmpty()) return;
        if (layer->getName() != keepName) return;
        graphic->activateLayer(layer);
        if (auto* other = graphic->findLayer(removeName))
            graphic->removeLayer(other);
    }
};

} // namespace

TEST_CASE("Staging and allocation faults refuse a dimension copy before publication",
          "[copy][dimension][d7]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    for (const auto point : {LC_CopyPublicationFault::Point::Staging,
                             LC_CopyPublicationFault::Point::Allocation}) {
        INFO(static_cast<int>(point));
        Drawing source;
        auto* named = new LC_DimStyle(QStringLiteral("Shop"));
        named->text()->setStyle(QStringLiteral("Standard"));
        source.m_graphic.getDimStyleList()->addDimStyle(named);
        auto* dimension = addAligned(source.m_graphic, QStringLiteral("Shop"));
        auto* sibling = new RS_Line(&source.m_graphic, {20, 0}, {21, 0});
        source.m_graphic.addEntity(sibling);
        source.m_graphic.select(QList<RS_Entity*>{dimension, sibling}, true);
        QList<RS_Entity*> selection{dimension, sibling};
        LC_CopyPublicationFault::Guard fault(point);
        const auto copied = LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic);
        REQUIRE(copied.size() == 1);
        CHECK(copied.front() == sibling);
        auto* clipboard = RS_CLIPBOARD->getGraphic();
        REQUIRE(clipboard->count() == 1);
        CHECK(clipboard->entityAt(0)->rtti() == RS2::EntityLine);
        CHECK(clipboard->getDimStyleList()->findByName(QStringLiteral("Shop")) == nullptr);
    }
}

TEST_CASE("A style publication fault keeps a later sibling when no table record was added",
          "[copy][dimension][d7]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    auto* named = new LC_DimStyle(QStringLiteral("Shop"));
    named->text()->setStyle(QStringLiteral("Standard"));
    source.m_graphic.getDimStyleList()->addDimStyle(named);
    auto* dimension = addAligned(source.m_graphic, QStringLiteral("Shop"));
    auto* sibling = new RS_Line(&source.m_graphic, {20, 0}, {21, 0});
    source.m_graphic.addEntity(sibling);
    source.m_graphic.select(QList<RS_Entity*>{dimension, sibling}, true);
    QList<RS_Entity*> selection{dimension, sibling};
    LC_CopyPublicationFault::Guard fault(LC_CopyPublicationFault::Point::Style);
    const auto copied = LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic);
    REQUIRE(copied.size() == 1);
    CHECK(copied.front() == sibling);
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    CHECK(clipboard->getDimStyleList()->findByName(QStringLiteral("Shop")) == nullptr);
}

TEST_CASE("A block publication fault after a published style refuses later siblings",
          "[copy][dimension][d7]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    auto* named = new LC_DimStyle(QStringLiteral("Shop"));
    named->text()->setStyle(QStringLiteral("Standard"));
    source.m_graphic.getDimStyleList()->addDimStyle(named);
    source.addBlock("LifeCache", [&](RS_Block& block) {
        addAligned(block, QStringLiteral("Shop"));
    });
    auto* insert = source.addInsert("LifeCache", {0, 0}, 0);
    auto* sibling = new RS_Line(&source.m_graphic, {20, 0}, {21, 0});
    source.m_graphic.addEntity(sibling);
    source.m_graphic.select(QList<RS_Entity*>{insert, sibling}, true);
    QList<RS_Entity*> selection{insert, sibling};
    {
        LC_CopyPublicationFault::Guard fault(LC_CopyPublicationFault::Point::Block);
        const auto copied = LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic);
        CHECK(copied.isEmpty());
        auto* clipboard = RS_CLIPBOARD->getGraphic();
        REQUIRE(clipboard->getDimStyleList()->findByName(QStringLiteral("Shop")));
        CHECK(clipboard->findBlock(QStringLiteral("LifeCache")) == nullptr);
        CHECK(clipboard->count() == 0);
    }
    const auto retried = LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic);
    REQUIRE(retried.size() == 2);
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    CHECK(clipboard->getDimStyleList()->findByName(QStringLiteral("Shop")));
    CHECK(clipboard->findBlock(QStringLiteral("LifeCache")));
}

TEST_CASE("Layer, linetype, text-style, rebind, refresh and notification faults refuse publication",
          "[copy][paste][insert][dimension][d7]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;

    SECTION("layer") {
        Drawing source;
        auto* layer = new RS_Layer(QStringLiteral("DimLayer"));
        source.m_graphic.addLayer(layer);
        auto* dimension = addAligned(source.m_graphic);
        dimension->setLayer(layer);
        source.m_graphic.select(QList<RS_Entity*>{dimension}, true);
        QList<RS_Entity*> selection{dimension};
        LC_CopyPublicationFault::Guard fault(LC_CopyPublicationFault::Point::Layer);
        CHECK(LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic).isEmpty());
        CHECK(RS_CLIPBOARD->getGraphic()->count() == 0);
        CHECK(RS_CLIPBOARD->getGraphic()->findLayer(QStringLiteral("DimLayer")) == nullptr);
    }
    SECTION("linetype") {
        Drawing source;
        auto* named = new LC_DimStyle(QStringLiteral("Shop"));
        named->text()->setStyle(QStringLiteral("Standard"));
        named->dimensionLine()->setLineType(QStringLiteral("ShopDash"));
        source.m_graphic.getDimStyleList()->addDimStyle(named);
        auto* dash = new LC_LineType(QStringLiteral("ShopDash"));
        dash->pattern = {2.5, -1};
        REQUIRE(source.m_graphic.addLineType(dash));
        auto* dimension = addAligned(source.m_graphic, QStringLiteral("Shop"));
        auto* sibling = new RS_Line(&source.m_graphic, {20, 0}, {21, 0});
        source.m_graphic.addEntity(sibling);
        source.m_graphic.select(QList<RS_Entity*>{dimension, sibling}, true);
        QList<RS_Entity*> selection{dimension, sibling};
        {
            LC_CopyPublicationFault::Guard fault(LC_CopyPublicationFault::Point::LineType);
            CHECK(LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic).isEmpty());
            auto* clipboard = RS_CLIPBOARD->getGraphic();
            REQUIRE(clipboard->getDimStyleList()->findByName(QStringLiteral("Shop")));
            CHECK(clipboard->findLineType(QStringLiteral("ShopDash")) == nullptr);
            CHECK(clipboard->count() == 0);
        }
        const auto retried = LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic);
        REQUIRE(retried.size() == 2);
        CHECK(RS_CLIPBOARD->getGraphic()->findLineType(QStringLiteral("ShopDash")));
    }
    SECTION("text style") {
        Drawing source;
        auto* text = new LC_TextStyle();
        text->setName(QStringLiteral("ShopText"));
        text->setFontName(QStringLiteral("standard"));
        source.m_graphic.getTextStyleList()->addStyle(text);
        auto* named = new LC_DimStyle(QStringLiteral("Shop"));
        named->text()->setStyle(QStringLiteral("ShopText"));
        source.m_graphic.getDimStyleList()->addDimStyle(named);
        auto* dimension = addAligned(source.m_graphic, QStringLiteral("Shop"));
        source.m_graphic.select(QList<RS_Entity*>{dimension}, true);
        QList<RS_Entity*> selection{dimension};
        LC_CopyPublicationFault::Guard fault(LC_CopyPublicationFault::Point::TextStyle);
        CHECK(LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic).isEmpty());
        CHECK(RS_CLIPBOARD->getGraphic()->getTextStyleList()->find(QStringLiteral("ShopText")) == nullptr);
    }
    SECTION("rebind refresh and notification") {
        for (const auto point : {LC_CopyPublicationFault::Point::Rebind,
                                 LC_CopyPublicationFault::Point::Refresh,
                                 LC_CopyPublicationFault::Point::Notification}) {
            INFO(static_cast<int>(point));
            Drawing source;
            source.addBlock("LifeCache", [](RS_Block& block) {
                addAligned(block);
            });
            auto* insert = source.addInsert("LifeCache", {0, 0}, 0);
            source.m_graphic.select(QList<RS_Entity*>{insert}, true);
            QList<RS_Entity*> selection{insert};
            LC_CopyPublicationFault::Guard fault(point);
            CHECK(LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic).isEmpty());
            CHECK(RS_CLIPBOARD->getGraphic()->count() == 0);
        }
    }
}

TEST_CASE("Paste keeps destination-winning styles and retries after a publication fault",
          "[copy][paste][dimension][d7]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    auto* named = new LC_DimStyle(QStringLiteral("Shop"));
    named->text()->setStyle(QStringLiteral("Standard"));
    named->text()->setHeight(2.5);
    source.m_graphic.getDimStyleList()->addDimStyle(named);
    auto* dimension = addAligned(source.m_graphic, QStringLiteral("Shop"));
    source.copy({dimension}, {0, 0});

    Drawing destination;
    auto* existing = new LC_DimStyle(QStringLiteral("Shop"));
    existing->text()->setHeight(9.0);
    destination.m_graphic.getDimStyleList()->addDimStyle(existing);
    {
        LC_CopyPublicationFault::Guard fault(LC_CopyPublicationFault::Point::Notification);
        destination.paste(LC_CopyUtils::RS_PasteData({0, 0}));
        CHECK(destination.live(RS2::EntityDimAligned).empty());
        auto* kept = destination.m_graphic.getDimStyleList()->findByName(QStringLiteral("Shop"));
        REQUIRE(kept == existing);
        CHECK(kept->text()->height() == 9.0);
    }
    destination.paste(LC_CopyUtils::RS_PasteData({0, 0}));
    REQUIRE(destination.live(RS2::EntityDimAligned).size() == 1);
    auto* kept = destination.m_graphic.getDimStyleList()->findByName(QStringLiteral("Shop"));
    REQUIRE(kept == existing);
    CHECK(kept->text()->height() == 9.0);
}

TEST_CASE("Clipboard layer listeners keep live records after copy and after a later refusal",
          "[copy][dimension][d7]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    auto source = std::make_unique<Drawing>();
    auto* layer = new RS_Layer(QStringLiteral("HeldLayer"));
    source->m_graphic.addLayer(layer);
    auto* dimension = addAligned(source->m_graphic);
    dimension->setLayer(layer);
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    LayerHoldListener listener;
    clipboard->addLayerListListener(&listener);
    source->copy({dimension}, {0, 0});
    REQUIRE(listener.held);
    CHECK(listener.heldName == QStringLiteral("HeldLayer"));
    CHECK(clipboard->findLayer(QStringLiteral("HeldLayer")) == listener.held);
    source.reset();
    CHECK(clipboard->findLayer(QStringLiteral("HeldLayer")) == listener.held);
    CHECK(listener.held->getName() == QStringLiteral("HeldLayer"));
    clipboard->removeLayerListListener(&listener);

    Drawing mixed;
    auto* mixedLayer = new RS_Layer(QStringLiteral("HeldLayer"));
    mixed.m_graphic.addLayer(mixedLayer);
    auto* accepted = new RS_Line(&mixed.m_graphic, {0, 0}, {1, 0});
    accepted->setLayer(mixedLayer);
    mixed.m_graphic.addEntity(accepted);
    auto* named = new LC_DimStyle(QStringLiteral("Shop"));
    named->text()->setStyle(QStringLiteral("Standard"));
    mixed.m_graphic.getDimStyleList()->addDimStyle(named);
    mixed.addBlock("LifeCache", [&](RS_Block& block) {
        addAligned(block, QStringLiteral("Shop"));
    });
    auto* refusedInsert = mixed.addInsert("LifeCache", {4, 0}, 0);
    refusedInsert->setLayer(mixedLayer);
    mixed.m_graphic.select(QList<RS_Entity*>{accepted, refusedInsert}, true);
    QList<RS_Entity*> selection{accepted, refusedInsert};
    LayerHoldListener mixedListener;
    clipboard->addLayerListListener(&mixedListener);
    {
        LC_CopyPublicationFault::Guard fault(LC_CopyPublicationFault::Point::Block);
        const auto copied = LC_CopyUtils::copy({0, 0}, selection, &mixed.m_graphic);
        REQUIRE(copied.size() == 1);
        CHECK(copied.front() == accepted);
    }
    REQUIRE(mixedListener.held);
    CHECK(clipboard->findLayer(QStringLiteral("HeldLayer")) == mixedListener.held);
    CHECK(mixedListener.held->getName() == QStringLiteral("HeldLayer"));
    REQUIRE(clipboard->count() == 1);
    CHECK(clipboard->entityAt(0)->getLayer(false) == mixedListener.held);
    clipboard->removeLayerListListener(&mixedListener);
}

TEST_CASE("A layer listener may remove another layer during publication",
          "[copy][dimension][d7]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    Drawing source;
    auto* keep = new RS_Layer(QStringLiteral("KeepLayer"));
    auto* drop = new RS_Layer(QStringLiteral("DropLayer"));
    source.m_graphic.addLayer(keep);
    source.m_graphic.addLayer(drop);
    auto* first = new RS_Line(&source.m_graphic, {0, 0}, {1, 0});
    first->setLayer(drop);
    source.m_graphic.addEntity(first);
    auto* second = new RS_Line(&source.m_graphic, {2, 0}, {3, 0});
    second->setLayer(keep);
    source.m_graphic.addEntity(second);
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    LayerRemoveOtherListener listener;
    listener.graphic = clipboard;
    listener.keepName = QStringLiteral("KeepLayer");
    listener.removeName = QStringLiteral("DropLayer");
    clipboard->addLayerListListener(&listener);
    source.m_graphic.select(QList<RS_Entity*>{first, second}, true);
    QList<RS_Entity*> selection{first, second};
    const auto copied = LC_CopyUtils::copy({0, 0}, selection, &source.m_graphic);
    clipboard->removeLayerListListener(&listener);
    REQUIRE_FALSE(copied.isEmpty());
    CHECK(clipboard->findLayer(QStringLiteral("KeepLayer")));
    CHECK(clipboard->findLayer(QStringLiteral("DropLayer")) == nullptr);
    for (RS_Entity* entity : *clipboard) {
        if (entity == nullptr || entity->isDeleted()) continue;
        auto* live = entity->getLayer(false);
        REQUIRE(live);
        CHECK(clipboard->getLayerList()->contains(live));
    }
}

TEST_CASE("Paste after source destruction keeps destination definitions",
          "[copy][paste][dimension][d7]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    lc::test::SourceFonts fonts;
    auto source = std::make_unique<Drawing>();
    auto* named = new LC_DimStyle(QStringLiteral("Shop"));
    named->text()->setStyle(QStringLiteral("Standard"));
    source->m_graphic.getDimStyleList()->addDimStyle(named);
    auto* dimension = addAligned(source->m_graphic, QStringLiteral("Shop"));
    source->copy({dimension}, {0, 0});
    source.reset();

    Drawing destination;
    auto* existing = new LC_DimStyle(QStringLiteral("Shop"));
    existing->text()->setHeight(9.0);
    destination.m_graphic.getDimStyleList()->addDimStyle(existing);
    destination.paste(LC_CopyUtils::RS_PasteData({4, 5}));
    REQUIRE(destination.live(RS2::EntityDimAligned).size() == 1);
    auto* kept = destination.m_graphic.getDimStyleList()->findByName(QStringLiteral("Shop"));
    REQUIRE(kept == existing);
    CHECK(kept->text()->height() == 9.0);
}
