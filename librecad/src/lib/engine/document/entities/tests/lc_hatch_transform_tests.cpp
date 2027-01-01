/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// H4: hatch move, rotate, rotate2 and moveRotate stage every requested copy
// before publication. A second-copy failure refuses that source. Successful
// independent siblings stay. Mirror and stretch stay on their own paths.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <vector>

#include <QString>
#include <QStringList>

#include "lc_actiontestsupport.h"
#include "lc_filtertestsupport.h"
#include "lc_hatchdensity.h"
#include "lc_hatchtestsupport.h"
#include "rs_dialogfactory.h"
#include "rs_dialogfactoryinterface.h"
#include "rs_graphic.h"
#include "rs_hatch.h"
#include "rs_line.h"
#include "rs_modification.h"

namespace {

class CommandMessages final : public RS_DialogFactoryInterface {
public:
    QStringList m_messages;

    CommandMessages() : m_previous{RS_DialogFactory::instance()->getFactoryObject()} {
        RS_DialogFactory::instance()->setFactoryObject(this);
    }
    ~CommandMessages() override {
        RS_DialogFactory::instance()->setFactoryObject(m_previous);
    }
    CommandMessages(const CommandMessages&) = delete;
    CommandMessages& operator=(const CommandMessages&) = delete;

    void commandMessage(const QString& message) override {
        m_messages << message;
    }

private:
    RS_DialogFactoryInterface* m_previous;
};

void addRect(RS_EntityContainer& loop, double x1, double y1, double x2, double y2) {
    loop.addEntity(new RS_Line(&loop, {x1, y1}, {x2, y1}));
    loop.addEntity(new RS_Line(&loop, {x2, y1}, {x2, y2}));
    loop.addEntity(new RS_Line(&loop, {x2, y2}, {x1, y2}));
    loop.addEntity(new RS_Line(&loop, {x1, y2}, {x1, y1}));
}

RS_Hatch* addSolidRect(RS_Graphic& graphic, double x1, double y1, double x2, double y2) {
    auto* hatch = new RS_Hatch(&graphic, RS_HatchData(true, 1.0, 0.0, QStringLiteral("SOLID")));
    auto* loop = new RS_EntityContainer(hatch);
    addRect(*loop, x1, y1, x2, y2);
    hatch->addEntity(loop);
    graphic.addEntity(hatch);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    return hatch;
}

RS_Hatch* firstHatch(RS_EntityContainer& container) {
    for (RS_Entity* entity : container) {
        if (entity != nullptr && entity->rtti() == RS2::EntityHatch && !entity->isDeleted())
            return static_cast<RS_Hatch*>(entity);
    }
    return nullptr;
}

int liveHatchCount(RS_EntityContainer& container) {
    int count = 0;
    for (RS_Entity* entity : container) {
        if (entity != nullptr && entity->rtti() == RS2::EntityHatch && !entity->isDeleted())
            ++count;
    }
    return count;
}

RS_MoveData twoCopies(const RS_Vector& offset, bool keepOriginals) {
    RS_MoveData data;
    data.offset = offset;
    data.keepOriginals = keepOriginals;
    data.multipleCopies = true;
    data.number = 2;
    data.useCurrentLayer = false;
    data.useCurrentAttributes = false;
    return data;
}

void requireRefused(RS_Graphic& drawing, RS_Hatch* hatch, CommandMessages& messages,
                    const std::function<bool(LC_DocumentModificationBatch&)>& apply) {
    lc::test::TestGraphicView view;
    view.setDocument(&drawing);
    const bool published = drawing.undoableModify(view.getViewPort(), [&](LC_DocumentModificationBatch& ctx) {
        apply(ctx);
        CHECK_FALSE(ctx.success);
        CHECK(ctx.entitiesToAdd.isEmpty());
        return ctx.success;
    });
    CHECK_FALSE(published);
    CHECK_FALSE(hatch->isDeleted());
    CHECK(liveHatchCount(drawing) == 1);
    REQUIRE_FALSE(messages.m_messages.isEmpty());
    CHECK(messages.m_messages.join('\n').contains(QStringLiteral("Hatch transform refused")));
}

} // namespace

TEST_CASE("A hatch move stages every copy before publication",
          "[hatch][h4][move]") {
    REQUIRE(lc::test::application());
    RS_Graphic graphic;
    graphic.initForNewDocument();
    lc::test::TestGraphicView view;
    view.setDocument(&graphic);
    RS_Hatch* hatch = addSolidRect(graphic, 0, 0, 4, 3);
    const double area = hatch->getTotalArea();

    for (const bool keepOriginals : {false, true}) {
        CAPTURE(keepOriginals);
        RS_Graphic drawing;
        drawing.initForNewDocument();
        lc::test::TestGraphicView drawingView;
        drawingView.setDocument(&drawing);
        RS_Hatch* source = addSolidRect(drawing, 0, 0, 4, 3);
        RS_MoveData data;
        data.offset = {5.0, 1.0};
        data.keepOriginals = keepOriginals;
        data.useCurrentLayer = false;
        data.useCurrentAttributes = false;
        REQUIRE(drawing.undoableModify(drawingView.getViewPort(), [&](LC_DocumentModificationBatch& ctx) {
            RS_Modification::move(data, {source}, false, ctx);
            return ctx.success;
        }));
        CHECK(liveHatchCount(drawing) == (keepOriginals ? 2 : 1));
        CHECK(source->isDeleted() == !keepOriginals);
        RS_Hatch* moved = nullptr;
        for (RS_Entity* entity : drawing) {
            if (entity != nullptr && entity->rtti() == RS2::EntityHatch && !entity->isDeleted()
                && entity != source)
                moved = static_cast<RS_Hatch*>(entity);
        }
        if (!keepOriginals)
            moved = firstHatch(drawing);
        REQUIRE(moved);
        CHECK(moved->getTotalArea() == Catch::Approx(area).margin(1e-9));
        CHECK(moved->getMin().x == Catch::Approx(5.0).margin(1e-9));
        REQUIRE(drawing.undo());
        CHECK_FALSE(source->isDeleted());
        CHECK(liveHatchCount(drawing) == 1);
        REQUIRE(drawing.redo());
        CHECK(liveHatchCount(drawing) == (keepOriginals ? 2 : 1));
    }
}

TEST_CASE("A second hatch copy failure refuses that source and keeps a sibling",
          "[hatch][h4][move][copies]") {
    REQUIRE(lc::test::application());
    CommandMessages messages;
    RS_Graphic graphic;
    graphic.initForNewDocument();
    lc::test::TestGraphicView view;
    view.setDocument(&graphic);
    RS_Line borrowedLine{nullptr, {{20.0, 0.0}, {24.0, 0.0}}};
    auto* failing = new RS_Hatch(&graphic, RS_HatchData(true, 1.0, 0.0, QStringLiteral("SOLID")));
    auto* borrowedLoop = new RS_EntityContainer(failing, false);
    borrowedLoop->addEntity(&borrowedLine);
    failing->addEntity(borrowedLoop);
    graphic.addEntity(failing);
    RS_Hatch* sibling = addSolidRect(graphic, 10, 0, 14, 3);

    RS_MoveData data;
    data.offset = {5.0, 0.0};
    data.keepOriginals = false;
    data.useCurrentLayer = false;
    data.useCurrentAttributes = false;
    const bool published = graphic.undoableModify(view.getViewPort(), [&](LC_DocumentModificationBatch& ctx) {
        RS_Modification::move(data, {failing, sibling}, false, ctx);
        return ctx.success || !ctx.entitiesToAdd.isEmpty();
    });
    CHECK(published);
    CHECK_FALSE(failing->isDeleted());
    CHECK(sibling->isDeleted());
    CHECK(liveHatchCount(graphic) == 2);
    RS_Hatch* movedSibling = nullptr;
    for (RS_Entity* entity : graphic) {
        if (entity != nullptr && entity->rtti() == RS2::EntityHatch && !entity->isDeleted()
            && entity != failing)
            movedSibling = static_cast<RS_Hatch*>(entity);
    }
    REQUIRE(movedSibling);
    CHECK(movedSibling->getMin().x == Catch::Approx(15.0).margin(1e-9));
    REQUIRE_FALSE(messages.m_messages.isEmpty());
    CHECK(messages.m_messages.join('\n').contains(QStringLiteral("Hatch transform refused")));

    CommandMessages secondCopyMessages;
    RS_Graphic copies;
    copies.initForNewDocument();
    lc::test::TestGraphicView copiesView;
    copiesView.setDocument(&copies);
    RS_Hatch* source = addSolidRect(copies, 0, 0, 4, 3);
    const bool copiesPublished = copies.undoableModify(copiesView.getViewPort(), [&](LC_DocumentModificationBatch& ctx) {
        RS_Modification::move(twoCopies({std::numeric_limits<double>::max(), 0.0}, true),
                              {source}, false, ctx);
        CHECK_FALSE(ctx.success);
        CHECK(ctx.entitiesToAdd.isEmpty());
        return ctx.success;
    });
    CHECK_FALSE(copiesPublished);
    CHECK_FALSE(source->isDeleted());
    CHECK(liveHatchCount(copies) == 1);
    REQUIRE_FALSE(secondCopyMessages.m_messages.isEmpty());
    CHECK(secondCopyMessages.m_messages.join('\n').contains(QStringLiteral("Hatch transform refused")));
}

TEST_CASE("A refused hatch move keeps the original in both keep-original modes",
          "[hatch][h4][move][refuse]") {
    REQUIRE(lc::test::application());
    for (const bool keepOriginals : {false, true}) {
        CAPTURE(keepOriginals);
        CommandMessages messages;
        RS_Graphic graphic;
        graphic.initForNewDocument();
        lc::test::TestGraphicView view;
        view.setDocument(&graphic);
        RS_Hatch* hatch = addSolidRect(graphic, 0, 0, 4, 3);
        const RS_MoveData data = twoCopies({std::numeric_limits<double>::max(), 0.0}, keepOriginals);
        const bool published = graphic.undoableModify(view.getViewPort(), [&](LC_DocumentModificationBatch& ctx) {
            RS_Modification::move(data, {hatch}, false, ctx);
            CHECK_FALSE(ctx.success);
            CHECK(ctx.entitiesToAdd.isEmpty());
            return ctx.success;
        });
        CHECK_FALSE(published);
        CHECK_FALSE(hatch->isDeleted());
        CHECK(liveHatchCount(graphic) == 1);
        CHECK(hatch->getMin().x == Catch::Approx(0.0).margin(1e-9));
        REQUIRE_FALSE(messages.m_messages.isEmpty());
    }
}

TEST_CASE("A single max-offset hatch copy is refused and publishes nothing",
          "[hatch][h4][move][refuse]") {
    REQUIRE(lc::test::application());
    for (const bool keepOriginals : {false, true}) {
        CAPTURE(keepOriginals);
        CommandMessages messages;
        RS_Graphic graphic;
        graphic.initForNewDocument();
        RS_Hatch* hatch = addSolidRect(graphic, 0, 0, 4, 3);
        RS_MoveData data;
        data.offset = {std::numeric_limits<double>::max(), 0.0};
        data.keepOriginals = keepOriginals;
        data.useCurrentLayer = false;
        data.useCurrentAttributes = false;
        requireRefused(graphic, hatch, messages, [&](LC_DocumentModificationBatch& ctx) {
            RS_Modification::move(data, {hatch}, false, ctx);
            return ctx.success;
        });
        CHECK(hatch->getMin().x == Catch::Approx(0.0).margin(1e-9));
        CHECK(std::isfinite(hatch->getTotalArea()));
    }
}

TEST_CASE("Hatch rotate rotate2 and moveRotate refuse a second copy in both keep-original modes",
          "[hatch][h4][rotate][refuse]") {
    REQUIRE(lc::test::application());
    const double huge = std::numeric_limits<double>::max();

    for (const bool keepOriginals : {false, true}) {
        CAPTURE(keepOriginals);

        {
            CommandMessages messages;
            RS_Graphic drawing;
            drawing.initForNewDocument();
            RS_Hatch* hatch = addSolidRect(drawing, 0, 0, 4, 3);
            RS_RotateData rotate;
            rotate.center = {0.0, 0.0};
            rotate.angle = huge;
            rotate.keepOriginals = keepOriginals;
            rotate.multipleCopies = true;
            rotate.number = 2;
            rotate.useCurrentLayer = false;
            rotate.useCurrentAttributes = false;
            requireRefused(drawing, hatch, messages, [&](LC_DocumentModificationBatch& ctx) {
                return RS_Modification::rotate(rotate, {hatch}, false, ctx);
            });
        }

        {
            CommandMessages messages;
            RS_Graphic drawing;
            drawing.initForNewDocument();
            RS_Hatch* hatch = addSolidRect(drawing, 0, 0, 4, 3);
            RS_Rotate2Data rotate2;
            rotate2.center1 = {0.0, 0.0};
            rotate2.center2 = {1.0, 0.0};
            rotate2.angle1 = huge;
            rotate2.angle2 = 0.1;
            rotate2.keepOriginals = keepOriginals;
            rotate2.multipleCopies = true;
            rotate2.number = 2;
            rotate2.useCurrentLayer = false;
            rotate2.useCurrentAttributes = false;
            requireRefused(drawing, hatch, messages, [&](LC_DocumentModificationBatch& ctx) {
                return RS_Modification::rotate2(rotate2, {hatch}, false, ctx);
            });
        }

        {
            CommandMessages messages;
            RS_Graphic drawing;
            drawing.initForNewDocument();
            RS_Hatch* hatch = addSolidRect(drawing, 0, 0, 4, 3);
            RS_MoveRotateData moveRotate;
            moveRotate.referencePoint = {0.0, 0.0};
            moveRotate.offset = {huge, 0.0};
            moveRotate.angle = 0.25;
            moveRotate.keepOriginals = keepOriginals;
            moveRotate.multipleCopies = true;
            moveRotate.number = 2;
            moveRotate.useCurrentLayer = false;
            moveRotate.useCurrentAttributes = false;
            requireRefused(drawing, hatch, messages, [&](LC_DocumentModificationBatch& ctx) {
                return RS_Modification::moveRotate(moveRotate, {hatch}, false, ctx);
            });
        }
    }
}

TEST_CASE("Hatch rotate rotate2 and moveRotate stage copies before publication",
          "[hatch][h4][rotate]") {
    REQUIRE(lc::test::application());
    RS_Graphic graphic;
    graphic.initForNewDocument();
    lc::test::TestGraphicView view;
    view.setDocument(&graphic);
    RS_Hatch* hatch = addSolidRect(graphic, 0, 0, 4, 3);

    RS_RotateData rotate;
    rotate.center = {0.0, 0.0};
    rotate.angle = 0.3;
    rotate.keepOriginals = true;
    rotate.useCurrentLayer = false;
    rotate.useCurrentAttributes = false;
    REQUIRE(graphic.undoableModify(view.getViewPort(), [&](LC_DocumentModificationBatch& ctx) {
        return RS_Modification::rotate(rotate, {hatch}, false, ctx);
    }));
    CHECK(liveHatchCount(graphic) == 2);
    REQUIRE(graphic.undo());
    CHECK(liveHatchCount(graphic) == 1);

    RS_Rotate2Data rotate2;
    rotate2.center1 = {0.0, 0.0};
    rotate2.center2 = {1.0, 0.0};
    rotate2.angle1 = 0.2;
    rotate2.angle2 = -0.1;
    rotate2.keepOriginals = true;
    rotate2.useCurrentLayer = false;
    rotate2.useCurrentAttributes = false;
    REQUIRE(graphic.undoableModify(view.getViewPort(), [&](LC_DocumentModificationBatch& ctx) {
        return RS_Modification::rotate2(rotate2, {hatch}, false, ctx);
    }));
    CHECK(liveHatchCount(graphic) == 2);
    REQUIRE(graphic.undo());

    RS_MoveRotateData moveRotate;
    moveRotate.referencePoint = {0.0, 0.0};
    moveRotate.offset = {2.0, 1.0};
    moveRotate.angle = 0.25;
    moveRotate.keepOriginals = true;
    moveRotate.useCurrentLayer = false;
    moveRotate.useCurrentAttributes = false;
    REQUIRE(graphic.undoableModify(view.getViewPort(), [&](LC_DocumentModificationBatch& ctx) {
        return RS_Modification::moveRotate(moveRotate, {hatch}, false, ctx);
    }));
    CHECK(liveHatchCount(graphic) == 2);
}

TEST_CASE("A hatch preview does not publish a refused second copy",
          "[hatch][h4][preview]") {
    REQUIRE(lc::test::application());
    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_Hatch* hatch = addSolidRect(graphic, 0, 0, 4, 3);
    LC_DocumentModificationBatch preview;
    RS_Modification::move(twoCopies({std::numeric_limits<double>::max(), 0.0}, true),
                          {hatch}, true, preview);
    CHECK_FALSE(preview.success);
    CHECK(preview.entitiesToAdd.isEmpty());
    CHECK(liveHatchCount(graphic) == 1);
    for (RS_Entity* entity : preview.entitiesToAdd)
        delete entity;
}

TEST_CASE("Dense missing-pattern and disabled-update hatches still move",
          "[hatch][h4][compat]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());

    lc::test::SourcePatterns patterns;
    LC_HatchDensityPolicy policy;
    policy.maxPieces = 1e5;
    LC_HatchDensity::ScopedPolicy guard{policy};

    RS_Graphic denseDrawing;
    denseDrawing.initForNewDocument();
    auto denseOwned = lc::test::makePatternHatch(
        QStringLiteral("ANSI31"), 1.0, 0.0,
        {lc::test::rectRing(0.0, 0.0, 9990.0, 9990.0)}, &denseDrawing);
    REQUIRE(denseOwned);
    RS_Hatch* dense = denseOwned.release();
    denseDrawing.addEntity(dense);
    REQUIRE(dense->getUpdateError() == RS_Hatch::HATCH_TOO_DENSE);
    CHECK(dense->isUpdateEnabled());

    RS_Graphic missingDrawing;
    missingDrawing.initForNewDocument();
    auto* missing = new RS_Hatch(&missingDrawing,
        RS_HatchData(false, 1.0, 0.0, QStringLiteral("LC_HATCHFIX_NO_SUCH_PATTERN")));
    auto* missingLoop = new RS_EntityContainer(missing);
    addRect(*missingLoop, 0, 0, 4, 3);
    missing->addEntity(missingLoop);
    missingDrawing.addEntity(missing);
    missing->update();
    REQUIRE(missing->getUpdateError() == RS_Hatch::HATCH_PATTERN_NOT_FOUND);

    RS_Graphic disabledDrawing;
    disabledDrawing.initForNewDocument();
    RS_Hatch* disabled = addSolidRect(disabledDrawing, 0, 0, 4, 3);
    disabled->setUpdateEnabled(false);

    RS_MoveData data;
    data.offset = {3.0, 2.0};
    data.keepOriginals = false;
    data.useCurrentLayer = false;
    data.useCurrentAttributes = false;

    auto moveOne = [&](RS_Graphic& drawing, RS_Hatch* hatch) {
        lc::test::TestGraphicView view;
        view.setDocument(&drawing);
        REQUIRE(drawing.undoableModify(view.getViewPort(), [&](LC_DocumentModificationBatch& ctx) {
            RS_Modification::move(data, {hatch}, false, ctx);
            return ctx.success;
        }));
        CHECK(hatch->isDeleted());
        RS_Hatch* moved = firstHatch(drawing);
        REQUIRE(moved);
        CHECK(moved->getMin().x == Catch::Approx(3.0).margin(1e-6));
    };
    moveOne(missingDrawing, missing);
    moveOne(disabledDrawing, disabled);
    moveOne(denseDrawing, dense);
    RS_Hatch* movedDense = firstHatch(denseDrawing);
    REQUIRE(movedDense);
    CHECK(movedDense->getUpdateError() == RS_Hatch::HATCH_TOO_DENSE);
    CHECK(movedDense->isUpdateEnabled());
}

TEST_CASE("Hatch mirror and stretch stay outside the move transaction",
          "[hatch][h4][mirror][stretch]") {
    REQUIRE(lc::test::application());
    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_Hatch* hatch = addSolidRect(graphic, 0, 0, 4, 3);
    hatch->mirror({0.0, 0.0}, {0.0, 1.0});
    CHECK(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    hatch->stretch({-5.0, -1.0}, {1.0, 4.0}, {1.0, 0.0});
    CHECK(hatch->getMin().x < 0.0);
}
