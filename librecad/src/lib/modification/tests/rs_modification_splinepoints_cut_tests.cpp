/****************************************************************************
**
** This file is part of the LibreCAD project, a 2D CAD program
**
** Copyright (C) 2026 LibreCAD.org
** Copyright (C) 2026 Dongxu Li (github.com/dxli)
**
** This program is free software; you can redistribute it and/or
** modify it under the terms of the GNU General Public License
** as published by the Free Software Foundation; either version 2
** of the License, or (at your option) any later version.
**
** This program is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU General Public License for more details.
**
** You should have received a copy of the GNU General Public License
** along with this program; if not, write to the Free Software
** Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
**
**********************************************************************/

// RS_Modification::cut on LC_SplinePoints has to publish both fragments, keep
// each fragment on the source locus, and restore the source on undo. The
// historical path cloned the uncut source as the first piece and kept the
// locus-changing LC_SplinePoints::cut result only for the second piece.

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "lc_actiontestsupport.h"
#include "lc_curvejet.h"
#include "lc_splinepoints.h"
#include "rs_graphic.h"
#include "rs_layer.h"
#include "rs_line.h"
#include "rs_modification.h"
#include "rs_pen.h"
#include "rs_spline.h"

namespace {

struct Drawing {
    const bool qtReady{lc::test::application() != nullptr};
    RS_Graphic graphic;
    lc::test::TestGraphicView view;
    LC_ActionContext context;

    Drawing() {
        graphic.initForNewDocument();
        graphic.onLoadingCompleted();
        view.setDocument(&graphic);
        context.setDocumentAndView(&graphic, &view);
    }

    bool modify(const RS_Document::FunUndoable& operation) {
        return graphic.undoableModify(view.getViewPort(), operation);
    }

    QList<RS_Entity*> live() const {
        QList<RS_Entity*> result;
        for (RS_Entity* entity : graphic) {
            if (entity != nullptr && !entity->isDeleted()) {
                result.append(entity);
            }
        }
        return result;
    }
};

LC_SplinePoints* addSpline(Drawing& drawing, const std::vector<RS_Vector>& controls, const bool closed) {
    LC_SplinePointsData data{closed, false};
    data.useControlPoints = true;
    data.controlPoints = controls;
    auto* spline = new LC_SplinePoints(&drawing.graphic, data);
    spline->setPen(RS_Pen(RS_Color(0, 0, 255), RS2::Width00, RS2::SolidLine));
    drawing.graphic.addEntity(spline);
    return spline;
}

RS_Vector pointOn(const LC_SplinePoints& spline, const double parameter) {
    LC_CurveJet jet;
    REQUIRE(spline.tryEvaluateJet(parameter, LC_CurveEvaluationSide::Right, jet));
    return jet.point;
}

void appendSamples(const RS_Entity& entity, std::vector<RS_Vector>& samples) {
    if (const auto* points = dynamic_cast<const LC_SplinePoints*>(&entity)) {
        const double end = static_cast<double>(points->getSegmentCount());
        REQUIRE(end > 0.0);
        for (int i = 0; i <= 40; ++i) {
            LC_CurveJet jet;
            const double t = end * static_cast<double>(i) / 40.0;
            REQUIRE(points->tryEvaluateJet(t,
                i == 40 ? LC_CurveEvaluationSide::Left : LC_CurveEvaluationSide::Right, jet));
            samples.push_back(jet.point);
        }
        return;
    }
    if (const auto* spline = dynamic_cast<const RS_Spline*>(&entity)) {
        double t0 = 0.0;
        double t1 = 0.0;
        REQUIRE(spline->getParameterDomain(t0, t1));
        for (int i = 0; i <= 40; ++i) {
            LC_CurveJet jet;
            const double t = t0 + (t1 - t0) * static_cast<double>(i) / 40.0;
            REQUIRE(spline->tryEvaluateJet(t,
                i == 40 ? LC_CurveEvaluationSide::Left : LC_CurveEvaluationSide::Right, jet));
            samples.push_back(jet.point);
        }
        return;
    }
    if (const auto* line = dynamic_cast<const RS_Line*>(&entity)) {
        for (int i = 0; i <= 8; ++i) {
            const double t = static_cast<double>(i) / 8.0;
            samples.push_back(line->getStartpoint() * (1.0 - t) + line->getEndpoint() * t);
        }
        return;
    }
    FAIL("cut fragment has an unexpected entity type");
}

double locusTolerance(const LC_SplinePoints& source) {
    double scale = 1.0;
    for (const RS_Vector& point : source.getControlPoints()) {
        scale = std::max(scale, std::abs(point.x));
        scale = std::max(scale, std::abs(point.y));
    }
    return 1.0e-8 * scale;
}

void checkOnSource(const LC_SplinePoints& source, const RS_Entity& piece) {
    std::vector<RS_Vector> samples;
    appendSamples(piece, samples);
    REQUIRE_FALSE(samples.empty());
    const double tolerance = locusTolerance(source);
    for (const RS_Vector& sample : samples) {
        CHECK(source.getDistanceToPoint(sample) <= tolerance);
    }
}

RS_Entity* pieceEndingNear(const QList<RS_Entity*>& pieces, const RS_Vector& start, const RS_Vector& end,
                           const double tolerance) {
    for (RS_Entity* piece : pieces) {
        if (piece->getStartpoint().distanceTo(start) <= tolerance
            && piece->getEndpoint().distanceTo(end) <= tolerance) {
            return piece;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("Cutting an open spline-points curve keeps both fragments on the source",
          "[modification][cut][splinepoints]") {
    Drawing drawing;
    LC_SplinePoints* source = addSpline(drawing, {{0.0, 0.0}, {2.0, 4.0}, {5.0, -1.0}, {8.0, 3.0}, {11.0, 0.0}}, false);
    const RS_Vector start = source->getStartpoint();
    const RS_Vector end = source->getEndpoint();
    const RS_Vector cut = pointOn(*source, 1.5);
    const double tolerance = locusTolerance(*source);
    const std::vector<RS_Vector> controlsBefore = source->getControlPoints();

    REQUIRE(drawing.modify([&](LC_DocumentModificationBatch& ctx) {
        CHECK(RS_Modification::cut(cut, source, ctx));
        CHECK(source->getControlPoints() == controlsBefore);
        CHECK_FALSE(source->isDeleted());
        return true;
    }));

    CHECK(source->isDeleted());
    const auto pieces = drawing.live();
    REQUIRE(pieces.size() == 2);
    RS_Entity* left = pieceEndingNear(pieces, start, cut, tolerance);
    RS_Entity* right = pieceEndingNear(pieces, cut, end, tolerance);
    REQUIRE(left != nullptr);
    REQUIRE(right != nullptr);
    CHECK(left != right);
    checkOnSource(*source, *left);
    checkOnSource(*source, *right);

    REQUIRE(drawing.graphic.undo());
    CHECK_FALSE(source->isDeleted());
    CHECK(drawing.live() == QList<RS_Entity*>{source});
    CHECK(source->getControlPoints() == controlsBefore);
    REQUIRE(drawing.graphic.redo());
    CHECK(source->isDeleted());
    CHECK(drawing.live().size() == 2);
}

TEST_CASE("Cutting a single-span spline-points quadratic keeps the split locus",
          "[modification][cut][splinepoints]") {
    Drawing drawing;
    LC_SplinePoints* source = addSpline(drawing, {{0.0, 0.0}, {3.0, 4.0}, {7.0, 0.0}}, false);
    const RS_Vector start = source->getStartpoint();
    const RS_Vector end = source->getEndpoint();
    const RS_Vector cut = pointOn(*source, 0.5);
    const double tolerance = locusTolerance(*source);

    REQUIRE(drawing.modify([&](LC_DocumentModificationBatch& ctx) {
        return RS_Modification::cut(cut, source, ctx);
    }));

    const auto pieces = drawing.live();
    REQUIRE(pieces.size() == 2);
    RS_Entity* left = pieceEndingNear(pieces, start, cut, tolerance);
    RS_Entity* right = pieceEndingNear(pieces, cut, end, tolerance);
    REQUIRE(left != nullptr);
    REQUIRE(right != nullptr);
    checkOnSource(*source, *left);
    checkOnSource(*source, *right);
}

TEST_CASE("Cutting a closed spline-points curve opens one fragment on the source",
          "[modification][cut][splinepoints]") {
    Drawing drawing;
    LC_SplinePoints* source = addSpline(drawing, {{0.0, 0.0}, {4.0, 0.0}, {4.0, 3.0}, {0.0, 3.0}}, true);
    const RS_Vector cut = pointOn(*source, 1.25);
    const double tolerance = locusTolerance(*source);

    REQUIRE(drawing.modify([&](LC_DocumentModificationBatch& ctx) {
        return RS_Modification::cut(cut, source, ctx);
    }));

    CHECK(source->isDeleted());
    const auto pieces = drawing.live();
    REQUIRE(pieces.size() == 1);
    CHECK(pieces.front()->getStartpoint().distanceTo(cut) <= tolerance);
    CHECK(pieces.front()->getEndpoint().distanceTo(cut) <= tolerance);
    checkOnSource(*source, *pieces.front());

    REQUIRE(drawing.graphic.undo());
    CHECK_FALSE(source->isDeleted());
    CHECK(source->isClosed());
    CHECK(drawing.live().size() == 1);
}

TEST_CASE("Cutting a spline-points curve keeps layer and pen and refuses an endpoint",
          "[modification][cut][splinepoints]") {
    Drawing drawing;
    auto* layer = new RS_Layer("cut-spline");
    drawing.graphic.addLayer(layer);
    LC_SplinePoints* source = addSpline(drawing, {{0.0, 0.0}, {2.0, 3.0}, {6.0, 0.0}, {9.0, 1.0}}, false);
    source->setLayer(layer);
    const RS_Pen pen(RS_Color(255, 0, 0), RS2::Width05, RS2::DashLine);
    source->setPen(pen);
    const RS_Vector cut = pointOn(*source, 0.75);

    {
        LC_DocumentModificationBatch refused;
        CHECK_FALSE(RS_Modification::cut(source->getStartpoint(), source, refused));
        CHECK(refused.entitiesToAdd.empty());
        CHECK(refused.entitiesToDelete.empty());
        CHECK_FALSE(source->isDeleted());
    }

    REQUIRE(drawing.modify([&](LC_DocumentModificationBatch& ctx) {
        if (!RS_Modification::cut(cut, source, ctx)) {
            return false;
        }
        ctx.dontSetActiveLayerAndPen();
        return true;
    }));
    const auto pieces = drawing.live();
    REQUIRE(pieces.size() == 2);
    for (RS_Entity* piece : pieces) {
        CHECK(piece->getLayer(false) == layer);
        CHECK(piece->getPen(false) == pen);
    }
}

TEST_CASE("Cutting a two-point spline-points line keeps both line fragments",
          "[modification][cut][splinepoints]") {
    Drawing drawing;
    LC_SplinePoints* source = addSpline(drawing, {{0.0, 0.0}, {8.0, 0.0}}, false);
    const RS_Vector start = source->getStartpoint();
    const RS_Vector end = source->getEndpoint();
    const RS_Vector cut = pointOn(*source, 0.25);
    const double tolerance = locusTolerance(*source);

    REQUIRE(drawing.modify([&](LC_DocumentModificationBatch& ctx) {
        return RS_Modification::cut(cut, source, ctx);
    }));

    const auto pieces = drawing.live();
    REQUIRE(pieces.size() == 2);
    RS_Entity* left = pieceEndingNear(pieces, start, cut, tolerance);
    RS_Entity* right = pieceEndingNear(pieces, cut, end, tolerance);
    REQUIRE(left != nullptr);
    REQUIRE(right != nullptr);
    checkOnSource(*source, *left);
    checkOnSource(*source, *right);
}

TEST_CASE("Cutting a high-origin spline-points curve keeps both fragments on the source",
          "[modification][cut][splinepoints]") {
    Drawing drawing;
    const RS_Vector origin{1.0e6, -2.0e6};
    LC_SplinePoints* source = addSpline(drawing,
        {origin + RS_Vector{0.0, 0.0}, origin + RS_Vector{2.0, 4.0}, origin + RS_Vector{5.0, -1.0},
         origin + RS_Vector{8.0, 3.0}, origin + RS_Vector{11.0, 0.0}},
        false);
    const RS_Vector start = source->getStartpoint();
    const RS_Vector end = source->getEndpoint();
    const RS_Vector cut = pointOn(*source, 2.5);
    const double tolerance = locusTolerance(*source);

    REQUIRE(drawing.modify([&](LC_DocumentModificationBatch& ctx) {
        return RS_Modification::cut(cut, source, ctx);
    }));

    const auto pieces = drawing.live();
    REQUIRE(pieces.size() == 2);
    RS_Entity* left = pieceEndingNear(pieces, start, cut, tolerance);
    RS_Entity* right = pieceEndingNear(pieces, cut, end, tolerance);
    REQUIRE(left != nullptr);
    REQUIRE(right != nullptr);
    checkOnSource(*source, *left);
    checkOnSource(*source, *right);
}
