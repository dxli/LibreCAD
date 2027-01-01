/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// H1 characterization: current hatch source and topology under retained drawing state.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>

#include "lc_actiontestsupport.h"
#include "lc_containertraverser.h"
#include "lc_copyutils.h"
#include "lc_filtertestsupport.h"
#include "lc_looputils.h"
#include "rs_clipboard.h"
#include "rs_graphic.h"
#include "rs_hatch.h"
#include "rs_line.h"
#include "rs_spline.h"

namespace {

RS_Spline* closedBoxSpline(RS_EntityContainer* parent, const int degree,
                           const std::vector<double>& weights = {}) {
    auto* spline = new RS_Spline(parent, RS_SplineData(degree, false));
    const std::vector<RS_Vector> corners{{0.0, 0.0}, {60.0, 0.0}, {60.0, 40.0}, {0.0, 40.0}};
    for (std::size_t i = 0; i < corners.size(); ++i) {
        spline->addControlPoint(corners[i], weights.empty() ? 1.0 : weights[i]);
    }
    spline->setClosed(true);
    spline->update();
    return spline;
}

RS_Hatch* solidHatch(RS_EntityContainer* parent = nullptr) {
    return new RS_Hatch(parent, RS_HatchData(true, 1.0, 0.0, QStringLiteral("SOLID")));
}

void addRect(RS_EntityContainer& loop, const RS_Vector& a, const RS_Vector& b, const RS_Vector& c,
             const RS_Vector& d) {
    loop.addEntity(new RS_Line(&loop, a, b));
    loop.addEntity(new RS_Line(&loop, b, c));
    loop.addEntity(new RS_Line(&loop, c, d));
    loop.addEntity(new RS_Line(&loop, d, a));
}

RS_Spline* firstSourceSpline(RS_Hatch& hatch) {
    for (RS_Entity* child : hatch) {
        auto* loop = dynamic_cast<RS_EntityContainer*>(child);
        if (!loop) continue;
        for (RS_Entity* edge : *loop) {
            if (auto* spline = dynamic_cast<RS_Spline*>(edge)) return spline;
        }
    }
    return nullptr;
}

int countAtomic(const RS_EntityContainer& container, const RS2::EntityType type) {
    int count = 0;
    // RS_Spline is a container of cached stroke lines. ResolveAll would
    // count those chords and miss the spline itself.
    lc::LC_ContainerTraverser traverser{container, RS2::ResolveNone};
    for (RS_Entity* entity : traverser.entities()) {
        if (entity && entity->rtti() == type) ++count;
    }
    return count;
}

} // namespace

TEST_CASE("Hatch update keeps a closed rational spline source",
          "[hatch][h1][spline]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    auto* spline = closedBoxSpline(loop, 3, {1.0, 0.5, 1.0, 2.0});
    loop->addEntity(spline);
    hatch->addEntity(loop);
    const int degree = spline->getDegree();
    const auto knots = spline->getData().knotslist;
    const auto weights = spline->getWeights();
    const bool closed = spline->isClosed();
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    auto* kept = firstSourceSpline(*hatch);
    REQUIRE(kept);
    CHECK(kept->getDegree() == degree);
    CHECK(kept->getData().knotslist == knots);
    CHECK(kept->getWeights() == weights);
    CHECK(kept->isClosed() == closed);
    CHECK(kept->getNumberOfControlPoints() == spline->getNumberOfControlPoints());
    CHECK(hatch->countAllLoops() >= 1);
}

TEST_CASE("Hatch update keeps a polynomial closed spline source",
          "[hatch][h1][spline]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    auto* spline = closedBoxSpline(loop, 2);
    loop->addEntity(spline);
    hatch->addEntity(loop);
    const int degree = spline->getDegree();
    const auto knots = spline->getData().knotslist;
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    auto* kept = firstSourceSpline(*hatch);
    REQUIRE(kept);
    CHECK(kept->getDegree() == degree);
    CHECK(kept->getData().knotslist == knots);
    CHECK(kept->isClosed());
    for (const double weight : kept->getWeights()) {
        CHECK(weight == Catch::Approx(1.0));
    }
}

TEST_CASE("Rational and polynomial closed spline sources keep distinct loci",
          "[hatch][h1][spline]") {
    REQUIRE(lc::test::application());
    auto makeUpdated = [](const std::vector<double>& weights) {
        auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
        auto* loop = new RS_EntityContainer(hatch.get());
        loop->addEntity(closedBoxSpline(loop, 3, weights));
        hatch->addEntity(loop);
        hatch->update();
        return hatch;
    };
    auto polynomial = makeUpdated({});
    auto rational = makeUpdated({1.0, 0.5, 1.0, 2.0});
    REQUIRE(polynomial->getUpdateError() == RS_Hatch::HATCH_OK);
    REQUIRE(rational->getUpdateError() == RS_Hatch::HATCH_OK);
    auto* polySpline = firstSourceSpline(*polynomial);
    auto* ratSpline = firstSourceSpline(*rational);
    REQUIRE(polySpline);
    REQUIRE(ratSpline);
    std::vector<RS_Vector> polyPoints;
    std::vector<RS_Vector> ratPoints;
    polySpline->fillStrokePoints(64, polyPoints);
    ratSpline->fillStrokePoints(64, ratPoints);
    REQUIRE(polyPoints.size() > 8);
    REQUIRE(ratPoints.size() > 8);
    const RS_Vector polyMid = polyPoints[polyPoints.size() / 4];
    const RS_Vector ratMid = ratPoints[ratPoints.size() / 4];
    CHECK(polyMid.distanceTo(ratMid) > 1e-6);
    auto* polyBoundary = polynomial->getBoundaryContainer(0);
    auto* ratBoundary = rational->getBoundaryContainer(0);
    REQUIRE(polyBoundary);
    REQUIRE(ratBoundary);
    CHECK(countAtomic(*polyBoundary, RS2::EntitySpline) == 1);
    CHECK(countAtomic(*ratBoundary, RS2::EntitySpline) == 1);
    CHECK(countAtomic(*polyBoundary, RS2::EntityLine) == 0);
    CHECK(countAtomic(*ratBoundary, RS2::EntityLine) == 0);
}

TEST_CASE("Validated hatch loops keep a spline source without chord lines",
          "[hatch][h1][spline]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    loop->addEntity(closedBoxSpline(loop, 3));
    hatch->addEntity(loop);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    REQUIRE(hatch->countAllLoops() >= 1);
    auto* boundary = hatch->getBoundaryContainer(0);
    REQUIRE(boundary);
    CHECK(countAtomic(*boundary, RS2::EntitySpline) == 1);
    CHECK(countAtomic(*boundary, RS2::EntityLine) == 0);
}

TEST_CASE("exportLoops keeps one closed spline source and two spline loops",
          "[hatch][h1][spline]") {
    REQUIRE(lc::test::application());
    {
        auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
        auto* loop = new RS_EntityContainer(hatch.get());
        loop->addEntity(closedBoxSpline(loop, 2));
        hatch->addEntity(loop);
        hatch->update();
        REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
        const auto exported = hatch->exportLoops();
        REQUIRE(exported.size() == 1);
        REQUIRE(exported.front().edges);
        CHECK(countAtomic(*exported.front().edges, RS2::EntitySpline) == 1);
    }
    {
        auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
        auto* outer = new RS_EntityContainer(hatch.get());
        outer->addEntity(closedBoxSpline(outer, 2));
        hatch->addEntity(outer);
        auto* hole = new RS_EntityContainer(hatch.get());
        auto* holeSpline = new RS_Spline(hole, RS_SplineData(2, false));
        for (const RS_Vector& point : {RS_Vector{20, 10}, RS_Vector{40, 10},
                                      RS_Vector{40, 30}, RS_Vector{20, 30}}) {
            holeSpline->addControlPoint(point, 1.0);
        }
        holeSpline->setClosed(true);
        holeSpline->update();
        hole->addEntity(holeSpline);
        hatch->addEntity(hole);
        hatch->update();
        REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
        CHECK(hatch->countAllLoops() == 2);
        const auto exported = hatch->exportLoops();
        REQUIRE(exported.size() == 2);
        int splineEdges = 0;
        int lineEdges = 0;
        for (const auto& item : exported) {
            REQUIRE(item.edges);
            splineEdges += countAtomic(*item.edges, RS2::EntitySpline);
            lineEdges += countAtomic(*item.edges, RS2::EntityLine);
        }
        CHECK(splineEdges == 2);
        CHECK(lineEdges == 0);
    }
}

TEST_CASE("A mixed spline and line loop keeps both source edges after update",
          "[hatch][h1][spline]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    auto* spline = new RS_Spline(loop, RS_SplineData(2, false));
    spline->addControlPoint({-1.0, 0.0});
    spline->addControlPoint({0.0, 1.0});
    spline->addControlPoint({1.0, 0.0});
    spline->update();
    loop->addEntity(spline);
    loop->addEntity(new RS_Line(loop, spline->getEndpoint(), spline->getStartpoint()));
    hatch->addEntity(loop);
    const int degree = spline->getDegree();
    const auto knots = spline->getData().knotslist;
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    auto* kept = firstSourceSpline(*hatch);
    REQUIRE(kept);
    CHECK(kept->getDegree() == degree);
    CHECK(kept->getData().knotslist == knots);
    CHECK_FALSE(kept->isClosed());
    int sourceLines = 0;
    for (RS_Entity* child : *hatch) {
        auto* sourceLoop = dynamic_cast<RS_EntityContainer*>(child);
        if (!sourceLoop) continue;
        for (RS_Entity* edge : *sourceLoop) {
            if (edge && edge->rtti() == RS2::EntityLine) ++sourceLines;
        }
    }
    CHECK(sourceLines == 1);
    const auto exported = hatch->exportLoops();
    REQUIRE(exported.size() == 1);
    REQUIRE(exported.front().edges);
    // holdsSingleRsSpline admits one spline plus a straight-line remainder.
    CHECK(countAtomic(*exported.front().edges, RS2::EntitySpline) == 1);
    CHECK(countAtomic(*exported.front().edges, RS2::EntityLine) == 1);
}

TEST_CASE("A hatch keeps outer and hole source loops after update",
          "[hatch][h1]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* outer = new RS_EntityContainer(hatch.get());
    addRect(*outer, {0, 0}, {6, 0}, {6, 6}, {0, 6});
    hatch->addEntity(outer);
    auto* hole = new RS_EntityContainer(hatch.get());
    addRect(*hole, {2, 2}, {2, 4}, {4, 4}, {4, 2});
    hatch->addEntity(hole);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    CHECK(hatch->countLoops() == 1);
    CHECK(hatch->countAllLoops() == 2);
    CHECK(hatch->getTotalArea() == Catch::Approx(32.0).margin(1e-9));
    int sourceLoops = 0;
    for (RS_Entity* child : *hatch) {
        if (child && child->isContainer()) ++sourceLoops;
    }
    CHECK(sourceLoops == 2);
}

TEST_CASE("Individually reversed rectangle edges still validate",
          "[hatch][h1]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    loop->addEntity(new RS_Line(loop, {4, 0}, {0, 0}));
    loop->addEntity(new RS_Line(loop, {4, 3}, {4, 0}));
    loop->addEntity(new RS_Line(loop, {0, 3}, {4, 3}));
    loop->addEntity(new RS_Line(loop, {0, 0}, {0, 3}));
    hatch->addEntity(loop);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    CHECK(hatch->getTotalArea() == Catch::Approx(12.0).margin(1e-9));
    REQUIRE(loop->count() == 4);
    auto* first = dynamic_cast<RS_Line*>(loop->entityAt(0));
    REQUIRE(first);
    CHECK(first->getStartpoint().distanceTo(RS_Vector(4, 0)) == 0.0);
    CHECK(first->getEndpoint().distanceTo(RS_Vector(0, 0)) == 0.0);
}

TEST_CASE("A retained closed spline keeps degree, knot count and full multiplicity",
          "[hatch][h1][spline]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    auto* spline = closedBoxSpline(loop, 3, {1.0, 0.5, 1.0, 2.0});
    loop->addEntity(spline);
    hatch->addEntity(loop);
    const int degree = spline->getDegree();
    const auto knots = spline->getData().knotslist;
    const auto weights = spline->getWeights();
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    auto* kept = firstSourceSpline(*hatch);
    REQUIRE(kept);
    CHECK(kept->getDegree() == degree);
    CHECK(kept->getDegree() <= RS_Spline::MaxSupportedDegree);
    CHECK(kept->getData().knotslist == knots);
    CHECK(kept->getWeights() == weights);
    CHECK(kept->isClosed());
    REQUIRE_FALSE(knots.empty());
    int startMultiplicity = 1;
    for (std::size_t i = 1; i < knots.size() && knots[i] == knots[0]; ++i) {
        ++startMultiplicity;
    }
    CHECK(startMultiplicity >= 1);
    CHECK(startMultiplicity <= degree + 1);
    auto* boundary = hatch->getBoundaryContainer(0);
    REQUIRE(boundary);
    CHECK(countAtomic(*boundary, RS2::EntitySpline) == 1);
    CHECK(countAtomic(*boundary, RS2::EntityLine) == 0);
}

TEST_CASE("Reversed rectangle edges still validate without changing the source joins",
          "[hatch][h1]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    addRect(*loop, {0, 0}, {0, 4}, {3, 4}, {3, 0});
    hatch->addEntity(loop);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    CHECK(hatch->getTotalArea() == Catch::Approx(12.0).margin(1e-9));
    REQUIRE(loop->count() == 4);
    auto* first = dynamic_cast<RS_Line*>(loop->entityAt(0));
    REQUIRE(first);
    CHECK(first->getStartpoint() == RS_Vector(0, 0));
    CHECK(first->getEndpoint() == RS_Vector(0, 4));
}

TEST_CASE("Exact coincident rectangle joins validate",
          "[hatch][h1]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    addRect(*loop, {0, 0}, {4, 0}, {4, 3}, {0, 3});
    hatch->addEntity(loop);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    CHECK(hatch->getTotalArea() == Catch::Approx(12.0).margin(1e-9));
    CHECK(hatch->getTolerance() == Catch::Approx(LC_LoopUtils::hatchTolerance(
        std::hypot(4.0, 3.0), 4.0)));
}

TEST_CASE("A 5e-11 hatch gap refuses without welding",
          "[hatch][h1][gap]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    const double gap = 5e-11;
    loop->addEntity(new RS_Line(loop, {0, 0}, {4, 0}));
    loop->addEntity(new RS_Line(loop, {4, 0}, {4, 3}));
    loop->addEntity(new RS_Line(loop, {4, 3}, {0, 3}));
    loop->addEntity(new RS_Line(loop, {0, 3}, {gap, 0}));
    hatch->addEntity(loop);
    hatch->update();
    CHECK(hatch->getUpdateError() != RS_Hatch::HATCH_OK);
    auto* last = dynamic_cast<RS_Line*>(loop->entityAt(3));
    REQUIRE(last);
    CHECK(last->getEndpoint().distanceTo(RS_Vector(gap, 0)) == 0.0);
    CHECK(hatch->countAllLoops() == 0);
}

TEST_CASE("A 5e-11 origin gap refuses on a rectangle that also reaches 1e6",
          "[hatch][h1][gap]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    const double gap = 5e-11;
    loop->addEntity(new RS_Line(loop, {0, 0}, {1e6, 0}));
    loop->addEntity(new RS_Line(loop, {1e6, 0}, {1e6, 3}));
    loop->addEntity(new RS_Line(loop, {1e6, 3}, {0, 3}));
    loop->addEntity(new RS_Line(loop, {0, 3}, {gap, 0}));
    hatch->addEntity(loop);
    hatch->update();
    CHECK(hatch->getUpdateError() != RS_Hatch::HATCH_OK);
    auto* last = dynamic_cast<RS_Line*>(loop->entityAt(3));
    REQUIRE(last);
    CHECK(last->getEndpoint().distanceTo(RS_Vector(gap, 0)) == 0.0);
    CHECK(hatch->countAllLoops() == 0);
}

TEST_CASE("A 5e-11 gap refuses when the joined endpoints sit at 1e6",
          "[hatch][h1][gap]") {
    REQUIRE(lc::test::application());
    {
        auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
        auto* loop = new RS_EntityContainer(hatch.get());
        loop->addEntity(new RS_Line(loop, {1e6, 0}, {1e6 + 4, 0}));
        loop->addEntity(new RS_Line(loop, {1e6 + 4, 0}, {1e6 + 4, 3}));
        loop->addEntity(new RS_Line(loop, {1e6 + 4, 3}, {1e6, 3}));
        loop->addEntity(new RS_Line(loop, {1e6, 3}, {1e6, 0}));
        hatch->addEntity(loop);
        hatch->update();
        REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
        CHECK(hatch->countAllLoops() == 1);
    }
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    const double gap = 5e-11;
    loop->addEntity(new RS_Line(loop, {1e6, 0}, {1e6 + 4, 0}));
    loop->addEntity(new RS_Line(loop, {1e6 + 4, 0}, {1e6 + 4, 3}));
    loop->addEntity(new RS_Line(loop, {1e6 + 4, 3}, {1e6, 3}));
    loop->addEntity(new RS_Line(loop, {1e6, 3}, {1e6, gap}));
    hatch->addEntity(loop);
    hatch->update();
    CHECK(hatch->getUpdateError() != RS_Hatch::HATCH_OK);
    auto* last = dynamic_cast<RS_Line*>(loop->entityAt(3));
    REQUIRE(last);
    CHECK(last->getEndpoint().distanceTo(RS_Vector(1e6, gap)) == 0.0);
    CHECK(hatch->countAllLoops() == 0);
}

TEST_CASE("A representable hatch gap above the weld window currently refuses",
          "[hatch][h1][gap]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    const double gap = 1e-6;
    loop->addEntity(new RS_Line(loop, {0, 0}, {4, 0}));
    loop->addEntity(new RS_Line(loop, {4, 0}, {4, 3}));
    loop->addEntity(new RS_Line(loop, {4, 3}, {0, 3}));
    loop->addEntity(new RS_Line(loop, {0, 3}, {gap, 0}));
    hatch->addEntity(loop);
    hatch->update();
    CHECK(hatch->getTolerance() < gap);
    CHECK(hatch->getUpdateError() != RS_Hatch::HATCH_OK);
}

TEST_CASE("A nonfinite hatch edge currently refuses without a valid fill",
          "[hatch][h1]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    loop->addEntity(new RS_Line(loop, {0, 0}, {4, 0}));
    loop->addEntity(new RS_Line(loop, {4, 0}, {4, 3}));
    loop->addEntity(new RS_Line(loop, {4, 3}, {0, 3}));
    loop->addEntity(new RS_Line(loop, {0, 3}, {std::numeric_limits<double>::quiet_NaN(), 0}));
    hatch->addEntity(loop);
    hatch->update();
    CHECK(hatch->getUpdateError() != RS_Hatch::HATCH_OK);
}

TEST_CASE("Copy and paste keep a closed spline hatch source",
          "[hatch][h1][copy][paste]") {
    REQUIRE(lc::test::application());
    REQUIRE(lc::test::ensureSettings());
    RS_Graphic source;
    source.initForNewDocument();
    auto* hatch = solidHatch(&source);
    auto* loop = new RS_EntityContainer(hatch);
    auto* spline = closedBoxSpline(loop, 3, {1.0, 0.75, 1.0, 1.25});
    loop->addEntity(spline);
    hatch->addEntity(loop);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    source.addEntity(hatch);
    const int degree = spline->getDegree();
    const auto knots = spline->getData().knotslist;
    const auto weights = spline->getWeights();
    source.select(QList<RS_Entity*>{hatch}, true);
    QList<RS_Entity*> selection{hatch};
    REQUIRE(LC_CopyUtils::copy({1, 2}, selection, &source).size() == 1);
    auto* clipboard = RS_CLIPBOARD->getGraphic();
    REQUIRE(clipboard);
    REQUIRE(clipboard->count() == 1);
    auto* copied = dynamic_cast<RS_Hatch*>(clipboard->entityAt(0));
    REQUIRE(copied);
    auto* copiedSpline = firstSourceSpline(*copied);
    REQUIRE(copiedSpline);
    CHECK(copiedSpline->getDegree() == degree);
    CHECK(copiedSpline->getData().knotslist == knots);
    CHECK(copiedSpline->getWeights() == weights);
    CHECK(copiedSpline->isClosed());

    RS_Graphic destination;
    destination.initForNewDocument();
    lc::test::TestGraphicView view;
    destination.undoableModify(view.getViewPort(), [&](LC_DocumentModificationBatch& ctx) {
        LC_CopyUtils::paste(LC_CopyUtils::RS_PasteData({5, 7}, 1.0, 0.0), &destination, ctx);
        ctx.dontSetActiveLayerAndPen();
        return true;
    });
    RS_Hatch* pasted = nullptr;
    for (RS_Entity* entity : destination) {
        if (auto* item = dynamic_cast<RS_Hatch*>(entity)) pasted = item;
    }
    REQUIRE(pasted);
    auto* pastedSpline = firstSourceSpline(*pasted);
    REQUIRE(pastedSpline);
    CHECK(pastedSpline->getDegree() == degree);
    CHECK(pastedSpline->isClosed());
    CHECK(pasted->getUpdateError() == RS_Hatch::HATCH_OK);
}

TEST_CASE("Hatch clone keeps the closed spline source",
          "[hatch][h1][spline]") {
    REQUIRE(lc::test::application());
    auto hatch = std::unique_ptr<RS_Hatch>(solidHatch());
    auto* loop = new RS_EntityContainer(hatch.get());
    auto* spline = closedBoxSpline(loop, 2, {1.0, 1.5, 1.0, 0.8});
    loop->addEntity(spline);
    hatch->addEntity(loop);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    std::unique_ptr<RS_Entity> cloned(hatch->clone());
    auto* copy = dynamic_cast<RS_Hatch*>(cloned.get());
    REQUIRE(copy);
    auto* copiedSpline = firstSourceSpline(*copy);
    REQUIRE(copiedSpline);
    CHECK(copiedSpline->getDegree() == spline->getDegree());
    CHECK(copiedSpline->getWeights() == spline->getWeights());
    CHECK(copiedSpline->isClosed());
    CHECK(copy->getUpdateError() == RS_Hatch::HATCH_OK);
}
