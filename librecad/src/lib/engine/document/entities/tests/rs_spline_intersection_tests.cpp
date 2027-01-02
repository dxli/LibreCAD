/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// Analytic RS_Spline intersections: count, residual, domain and distinct roots.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "lc_hatchtestsupport.h"
#include "lc_hyperbola.h"
#include "lc_offsetcurve.h"
#include "lc_offsetsource.h"
#include "lc_parabola.h"
#include "lc_splinebuilders.h"
#include "lc_splinepoints.h"
#include "rs_arc.h"
#include "rs_circle.h"
#include "rs_constructionline.h"
#include "rs_ellipse.h"
#include "rs_information.h"
#include "rs_entitycontainer.h"
#include "rs_block.h"
#include "rs_graphic.h"
#include "rs_hatch.h"
#include "rs_insert.h"
#include "rs_line.h"
#include "rs_polyline.h"
#include "rs_settings.h"
#include "rs_spline.h"
#include "rs_system.h"

using Catch::Approx;

namespace {

std::vector<RS_Vector> distinctHits(const RS_VectorSolutions& hits) {
    std::vector<RS_Vector> points;
    for (const RS_Vector& hit : hits) {
        if (!hit.valid) {
            continue;
        }
        const bool duplicate = std::any_of(points.begin(), points.end(), [&](const RS_Vector& kept) {
            return kept.distanceTo(hit) <= 1e-8 * std::max({1.0, std::abs(hit.x), std::abs(hit.y)});
        });
        if (!duplicate) {
            points.push_back(hit);
        }
    }
    std::sort(points.begin(), points.end(), [](const RS_Vector& a, const RS_Vector& b) {
        return a.x < b.x || (a.x == b.x && a.y < b.y);
    });
    return points;
}

RS_Spline quadraticPeak(const RS_Vector& shift = {}, const double scale = 1.0) {
    RS_Spline spline = makeSpline(2, {
        RS_Vector(0, 0) * scale + shift,
        RS_Vector(1, 2) * scale + shift,
        RS_Vector(2, 0) * scale + shift
    }, {0, 0, 0, 1, 1, 1});
    spline.update();
    return spline;
}

void requireResidual(const RS_Spline& spline, const RS_Entity& other, const RS_Vector& hit,
                     const double margin) {
    REQUIRE(hit.valid);
    CHECK(spline.isPointOnEntity(hit, margin));
    CHECK(other.isPointOnEntity(hit, margin));
    double t0 = 0;
    double t1 = 0;
    REQUIRE(spline.getParameterDomain(t0, t1));
    CHECK(t1 > t0);
}

void requirePublished(const RS_Spline& spline, const RS_Entity& other,
                      const std::vector<RS_Vector>& expected, const double margin) {
    const auto direct = distinctHits(spline.getIntersection(&other));
    const auto published = distinctHits(RS_Information::getIntersection(&spline, &other, true));
    const auto reversed = distinctHits(RS_Information::getIntersection(&other, &spline, true));
    if (direct.size() != expected.size()) {
        for (const RS_Vector& hit : direct) {
            UNSCOPED_INFO("direct hit " << hit.x << " " << hit.y);
        }
    }
    REQUIRE(direct.size() == expected.size());
    REQUIRE(published.size() == expected.size());
    REQUIRE(reversed.size() == expected.size());
    REQUIRE(spline.getIntersection(&other).size() == expected.size());
    for (size_t i = 0; i < expected.size(); ++i) {
        CHECK(direct[i].x == Approx(expected[i].x).margin(margin));
        CHECK(direct[i].y == Approx(expected[i].y).margin(margin));
        CHECK(published[i].distanceTo(expected[i]) <= margin);
        CHECK(reversed[i].distanceTo(expected[i]) <= margin);
        requireResidual(spline, other, direct[i], margin);
    }
}

} // namespace

TEST_CASE("Quadratic spline line intersections keep tangents and shallow secants",
          "[RS_Spline][intersection][spline-intersect]") {
    const RS_Spline spline = quadraticPeak();
    const RS_Line tangent(RS_Vector(-1, 1), RS_Vector(3, 1));
    requirePublished(spline, tangent, {RS_Vector(1, 1)}, 1e-7);

    const RS_Line shallow(RS_Vector(-1, 1.0 - 1e-4), RS_Vector(3, 1.0 - 1e-4));
    const double height = 1.0 - 1e-4;
    const double root = std::sqrt(1.0 - height);
    const double left = 0.5 * (1.0 - root);
    const double right = 0.5 * (1.0 + root);
    requirePublished(spline, shallow,
                     {RS_Vector(2.0 * left, height), RS_Vector(2.0 * right, height)}, 1e-7);

    const RS_Line exterior(RS_Vector(-1, 1.1), RS_Vector(3, 1.1));
    requirePublished(spline, exterior, {}, 1e-7);

    const RS_Line reversed(RS_Vector(3, 1), RS_Vector(-1, 1));
    requirePublished(spline, reversed, {RS_Vector(1, 1)}, 1e-7);
}

TEST_CASE("Quadratic spline intersections survive scale and translation",
          "[RS_Spline][intersection][spline-intersect]") {
    const RS_Vector shift(1e6, -2e6);
    const RS_Spline moved = quadraticPeak(shift, 1.0);
    const RS_Line line(RS_Vector(-1, 1) + shift, RS_Vector(3, 1) + shift);
    requirePublished(moved, line, {RS_Vector(1, 1) + shift}, 1e-5);

    const RS_Spline scaled = quadraticPeak({}, 1e3);
    const RS_Line scaledLine(RS_Vector(-1e3, 1e3), RS_Vector(3e3, 1e3));
    requirePublished(scaled, scaledLine, {RS_Vector(1e3, 1e3)}, 1e-4);

    const RS_Circle circle(RS_CircleData(RS_Vector(1, 0) + shift, 1.0));
    requirePublished(moved, circle,
                     {RS_Vector(0, 0) + shift, RS_Vector(1, 1) + shift, RS_Vector(2, 0) + shift},
                     1e-5);
}

TEST_CASE("Quadratic spline conic intersections publish each distinct root once",
          "[RS_Spline][intersection][spline-intersect]") {
    const RS_Spline spline = quadraticPeak();
    const RS_Circle circle(RS_CircleData({1, 0}, 1.0));
    requirePublished(spline, circle, {RS_Vector(0, 0), RS_Vector(1, 1), RS_Vector(2, 0)}, 1e-7);

    const RS_Circle shallow(RS_CircleData({1, 0}, 1.0 - 1e-4));
    const auto shallowHits = distinctHits(spline.getIntersection(&shallow));
    REQUIRE(shallowHits.size() == 4);
    for (const RS_Vector& hit : shallowHits) {
        requireResidual(spline, shallow, hit, 1e-7);
    }
    CHECK(RS_Information::getIntersection(&spline, &shallow, true).size() == 4);

    const RS_Circle exterior(RS_CircleData({1, 0}, 0.5));
    requirePublished(spline, exterior, {}, 1e-7);

    const RS_Ellipse ellipse(nullptr, RS_EllipseData{{1, 0}, {2, 0}, 0.5, 0, 0, false});
    requirePublished(spline, ellipse, {RS_Vector(1, 1)}, 1e-7);

    const RS_Ellipse shallowEllipse(nullptr, RS_EllipseData{{1, 0}, {2, 0}, (1.0 - 1e-4) / 2.0, 0, 0, false});
    const auto ellipseHits = distinctHits(spline.getIntersection(&shallowEllipse));
    REQUIRE(ellipseHits.size() == 2);
    for (const RS_Vector& hit : ellipseHits) {
        requireResidual(spline, shallowEllipse, hit, 1e-6);
    }

    const RS_Arc arc(RS_ArcData({1, 0}, 1.0, 0.0, std::acos(-1.0), false));
    requirePublished(spline, arc, {RS_Vector(0, 0), RS_Vector(1, 1), RS_Vector(2, 0)}, 1e-7);
    const RS_Arc lower(RS_ArcData({1, 0}, 1.0, std::acos(-1.0), 2.0 * std::acos(-1.0), false));
    requirePublished(spline, lower, {RS_Vector(0, 0), RS_Vector(2, 0)}, 1e-7);

    const RS_Ellipse ellipticArc(nullptr, RS_EllipseData{{1, 0}, {2, 0}, 0.5, 0.0, std::acos(-1.0), false});
    requirePublished(spline, ellipticArc, {RS_Vector(1, 1)}, 1e-7);
    const RS_Ellipse lowerEllipse(nullptr, RS_EllipseData{{1, 0}, {2, 0}, 0.5, std::acos(-1.0), 2.0 * std::acos(-1.0), false});
    requirePublished(spline, lowerEllipse, {}, 1e-7);
}

TEST_CASE("A spline intersects a spline-points curve on the shared locus",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();

    LC_SplinePointsData lineData{false, false};
    lineData.useControlPoints = true;
    lineData.controlPoints = {{-1, 1.2}, {3, 1.2}};
    LC_SplinePoints line(nullptr, lineData);
    line.update();
    const double disc = std::sqrt(0.2);
    const auto cubicPoint = [](const double t) {
        const double u = 1.0 - t;
        return RS_Vector(6.0 * u * t * t + 2.0 * t * t * t, 6.0 * u * u * t + 6.0 * u * t * t);
    };
    requirePublished(cubic, line, {cubicPoint((1.0 - disc) / 2.0), cubicPoint((1.0 + disc) / 2.0)}, 1e-6);
    const auto sortedHits = [](RS_VectorSolutions hits) {
        std::vector<RS_Vector> points;
        for (const RS_Vector& hit : hits) {
            if (hit.valid) {
                points.push_back(hit);
            }
        }
        std::sort(points.begin(), points.end(), [](const RS_Vector& a, const RS_Vector& b) {
            return a.x < b.x || (a.x == b.x && a.y < b.y);
        });
        return points;
    };
    const auto direct = sortedHits(LC_SplinePoints::getIntersection(&line, &cubic));
    const auto directReversed = sortedHits(LC_SplinePoints::getIntersection(&cubic, &line));
    REQUIRE(direct.size() == 2);
    REQUIRE(directReversed.size() == 2);
    CHECK(direct[0].distanceTo(cubicPoint((1.0 - disc) / 2.0)) <= 1e-6);
    CHECK(direct[1].distanceTo(cubicPoint((1.0 + disc) / 2.0)) <= 1e-6);
    CHECK(directReversed[0].distanceTo(direct[0]) <= 1e-8);
    CHECK(directReversed[1].distanceTo(direct[1]) <= 1e-8);

    LC_SplinePointsData missData{false, false};
    missData.useControlPoints = true;
    missData.controlPoints = {{-1, 3}, {3, 3}};
    LC_SplinePoints miss(nullptr, missData);
    miss.update();
    requirePublished(cubic, miss, {}, 1e-6);
    CHECK(LC_SplinePoints::getIntersection(&miss, &cubic).empty());
    CHECK(LC_SplinePoints::getIntersection(&cubic, &miss).empty());

    const RS_Spline peak = quadraticPeak();
    LC_SplinePointsData tangentData{false, false};
    tangentData.useControlPoints = true;
    tangentData.controlPoints = {{0, 1}, {1, 1}, {2, 1}};
    LC_SplinePoints tangent(nullptr, tangentData);
    tangent.update();
    requirePublished(peak, tangent, {RS_Vector(1, 1)}, 1e-6);
}

TEST_CASE("Nested quadratic spline pairs recover the shared tangent",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline first = quadraticPeak();
    RS_Spline second = makeSpline(2, {{0, 1}, {1, 1}, {2, 1}}, {0, 0, 0, 1, 1, 1});
    second.update();
    requirePublished(first, second, {RS_Vector(1, 1)}, 1e-6);

    RS_Spline chord = makeSpline(2, {{0, 0}, {1, 0}, {2, 0}}, {0, 0, 0, 1, 1, 1});
    chord.update();
    const auto ends = distinctHits(first.getIntersection(&chord));
    REQUIRE(ends.size() == 2);
    CHECK(ends[0].distanceTo(RS_Vector(0, 0)) <= 1e-6);
    CHECK(ends[1].distanceTo(RS_Vector(2, 0)) <= 1e-6);

    RS_Spline multi = makeSpline(2, {{0, 0}, {1, 2}, {2, 0}, {3, 2}, {4, 0}},
                                 {0, 0, 0, 1, 2, 3, 3, 3});
    multi.update();
    const RS_Line peaks(RS_Vector(-1, 1), RS_Vector(5, 1));
    requirePublished(multi, peaks, {
        RS_Vector(0.6111111111111112, 1),
        RS_Vector(1.5, 1),
        RS_Vector(2.5, 1),
        RS_Vector(3.388888888888889, 1)
    }, 1e-6);
}

TEST_CASE("Cubic spline line intersection matches an independent sample",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    const RS_Line line(RS_Vector(-1, 1), RS_Vector(3, 1));
    const auto hits = distinctHits(cubic.getIntersection(&line));
    REQUIRE(hits.size() == 2);
    for (const RS_Vector& hit : hits) {
        requireResidual(cubic, line, hit, 1e-6);
        CHECK(hit.y == Approx(1.0).margin(1e-6));
    }
    CHECK(RS_Information::getIntersection(&cubic, &line, true).size() == 2);
}

TEST_CASE("A spline intersects an infinite construction line on the curve",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    const RS_Vector first(0.37390096630005892, 1.2);
    const RS_Vector second(1.626099033699941, 1.2);

    const RS_ConstructionLine crossing(nullptr, RS_ConstructionLineData({-1, 1.2}, {3, 1.2}));
    requirePublished(cubic, crossing, {first, second}, 1e-6);

    // The defining points sit between the two crossings. A finite line on
    // that span misses the curve, and the construction line still meets it.
    const RS_Line shortLine(RS_Vector(0.8, 1.2), RS_Vector(1.2, 1.2));
    CHECK(RS_Information::getIntersection(&cubic, &shortLine, true).empty());
    const RS_ConstructionLine shortSpan(nullptr, RS_ConstructionLineData({0.8, 1.2}, {1.2, 1.2}));
    requirePublished(cubic, shortSpan, {first, second}, 1e-6);

    const RS_ConstructionLine exterior(nullptr, RS_ConstructionLineData({-1, 1.6}, {3, 1.6}));
    requirePublished(cubic, exterior, {}, 1e-6);

    const RS_ConstructionLine degenerate(nullptr, RS_ConstructionLineData({1, 1.2}, {1, 1.2}));
    CHECK_FALSE(cubic.usesCurveIntersection(&degenerate));
    CHECK(cubic.getIntersection(&degenerate).empty());
}

TEST_CASE("A spline intersects a polyline container on the child curve",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    const RS_Vector first(0.37390096630005892, 1.2);
    const RS_Vector second(1.626099033699941, 1.2);

    RS_Polyline crossing(nullptr);
    crossing.addVertex(RS_Vector{-1, 1.2});
    crossing.addVertex(RS_Vector{3, 1.2});
    CHECK(cubic.usesCurveIntersection(&crossing));
    requirePublished(cubic, crossing, {first, second}, 1e-6);

    const RS_Line upright(RS_Vector(first.x, 0.0), RS_Vector(first.x, 2.0));
    const auto lineHits = distinctHits(RS_Information::getIntersection(&upright, &crossing, true));
    REQUIRE(lineHits.size() == 1);
    CHECK(lineHits[0].distanceTo(first) <= 1e-6);

    RS_Polyline exterior(nullptr);
    exterior.addVertex(RS_Vector{-1, 1.6});
    exterior.addVertex(RS_Vector{3, 1.6});
    requirePublished(cubic, exterior, {}, 1e-6);

    const RS_Polyline empty(nullptr);
    CHECK_FALSE(cubic.usesCurveIntersection(&empty));
    CHECK(RS_Information::getIntersection(&cubic, &empty, true).empty());
}

TEST_CASE("A spline intersects a plain entity container on the child curve",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    const RS_Vector first(0.37390096630005892, 1.2);
    const RS_Vector second(1.626099033699941, 1.2);

    RS_Line child(RS_Vector{-1, 1.2}, RS_Vector{3, 1.2});
    requirePublished(cubic, child, {first, second}, 1e-6);

    RS_EntityContainer container;
    RS_Line* owned = static_cast<RS_Line*>(child.clone());
    owned->setParent(&container);
    container.addEntity(owned);
    CHECK(container.rtti() == RS2::EntityContainer);
    CHECK(cubic.usesCurveIntersection(&container));
    requirePublished(cubic, container, {first, second}, 1e-6);

    RS_EntityContainer nested;
    auto* inner = new RS_EntityContainer();
    inner->addEntity(static_cast<RS_Line*>(child.clone()));
    nested.addEntity(inner);
    requirePublished(cubic, nested, {first, second}, 1e-6);

    RS_EntityContainer exterior;
    RS_Line* exteriorLine = new RS_Line(&exterior, RS_Vector{-1, 1.6}, RS_Vector{3, 1.6});
    exterior.addEntity(exteriorLine);
    requirePublished(cubic, exterior, {}, 1e-6);

    const RS_EntityContainer empty;
    CHECK_FALSE(cubic.usesCurveIntersection(&empty));
    CHECK(RS_Information::getIntersection(&cubic, &empty, true).empty());
}

TEST_CASE("A spline intersects a hatch on the boundary curve",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    const RS_Vector first(0.37390096630005892, 1.2);
    const RS_Vector second(1.626099033699941, 1.2);

    const auto addLoop = [](RS_Hatch& hatch, const double y) {
        auto* loop = new RS_EntityContainer(&hatch);
        loop->addEntity(new RS_Line(loop, RS_Vector{-1, y}, RS_Vector{3, y}));
        loop->addEntity(new RS_Line(loop, RS_Vector{3, y}, RS_Vector{3, 2.0}));
        loop->addEntity(new RS_Line(loop, RS_Vector{3, 2.0}, RS_Vector{-1, 2.0}));
        loop->addEntity(new RS_Line(loop, RS_Vector{-1, 2.0}, RS_Vector{-1, y}));
        hatch.addEntity(loop);
    };

    RS_Hatch solid(nullptr, RS_HatchData(true, 1.0, 0.0, "SOLID"));
    addLoop(solid, 1.2);
    solid.update();
    CHECK(solid.rtti() == RS2::EntityHatch);
    CHECK(cubic.usesCurveIntersection(&solid));
    requirePublished(cubic, solid, {first, second}, 1e-6);

    // A non-solid hatch is a container. After update() it also owns pattern
    // lines as direct children; those lines are not the boundary.
    REQUIRE(lc::test::application() != nullptr);
    RS_Settings::init("LibreCAD", "LibreCAD-tests");
    RS_SYSTEM->init("LibreCAD", "tests", "librecad", "librecad_tests");
    lc::test::SourcePatterns patterns;
    RS_Hatch patterned(nullptr, RS_HatchData(false, 1.0, 0.0, "ANSI31"));
    addLoop(patterned, 1.2);
    patterned.update();
    CHECK(patterned.rtti() == RS2::EntityHatch);
    CHECK_FALSE(patterned.getData().solid);
    CHECK(patterned.isContainer());
    bool patternedHasLoop = false;
    bool patternedHasLine = false;
    for (RS_Entity* child : patterned) {
        if (child == nullptr) {
            continue;
        }
        patternedHasLoop = patternedHasLoop || child->isContainer();
        patternedHasLine = patternedHasLine || !child->isContainer();
    }
    CHECK(patternedHasLoop);
    CHECK(patternedHasLine);
    CHECK(cubic.usesCurveIntersection(&patterned));
    requirePublished(cubic, patterned, {first, second}, 1e-6);

    RS_Hatch exterior(nullptr, RS_HatchData(true, 1.0, 0.0, "SOLID"));
    addLoop(exterior, 1.6);
    exterior.update();
    requirePublished(cubic, exterior, {}, 1e-6);

    // A hatch whose only child is a direct line has no loop container.
    // The child still belongs to the published boundary.
    RS_Hatch direct(nullptr, RS_HatchData(true, 1.0, 0.0, "SOLID"));
    auto* directLine = new RS_Line(&direct, RS_Vector{-1, 1.2}, RS_Vector{3, 1.2});
    direct.addEntity(directLine);
    REQUIRE(direct.count() == 1);
    CHECK_FALSE(direct.firstEntity()->isContainer());
    requirePublished(cubic, *directLine, {first, second}, 1e-6);
    CHECK(cubic.getIntersection(&direct).size() == 2);
    CHECK(RS_Information::getIntersection(&direct, &cubic, false).size() == 2);
    CHECK(direct.isPointOnEntity(first, 1e-6));
    requirePublished(cubic, direct, {first, second}, 1e-6);
}

TEST_CASE("A spline intersects an insert on the child curve",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Settings::init("LibreCAD", "LibreCAD-tests");
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    const RS_Vector first(0.37390096630005892, 1.2);
    const RS_Vector second(1.626099033699941, 1.2);

    RS_Graphic graphic;
    graphic.initForNewDocument();
    auto* block = new RS_Block(&graphic, RS_BlockData(QStringLiteral("spline-insert"), RS_Vector{0, 0}, false));
    block->addEntity(new RS_Line(block, RS_Vector{-1, 1.2}, RS_Vector{3, 1.2}));
    REQUIRE(graphic.addBlock(block));
    RS_Insert insert(&graphic, RS_InsertData(QStringLiteral("spline-insert"), RS_Vector{0, 0},
                                            RS_Vector{1, 1}, 0, 1, 1, RS_Vector{0, 0}));
    insert.update();
    CHECK(insert.rtti() == RS2::EntityInsert);
    CHECK(cubic.usesCurveIntersection(&insert));
    requirePublished(cubic, insert, {first, second}, 1e-6);

    auto* peakBlock = new RS_Block(&graphic, RS_BlockData(QStringLiteral("spline-insert-peak"), RS_Vector{0, 0}, false));
    peakBlock->addEntity(new RS_Line(peakBlock, RS_Vector{-1, 0.5}, RS_Vector{3, 0.5}));
    REQUIRE(graphic.addBlock(peakBlock));
    RS_Insert peakInsert(&graphic, RS_InsertData(QStringLiteral("spline-insert-peak"), RS_Vector{0, 0},
                                                RS_Vector{1, 1}, 0, 1, 1, RS_Vector{0, 0}));
    peakInsert.update();
    const RS_Spline peak = quadraticPeak();
    requirePublished(peak, peakInsert, {RS_Vector(0.2928932188134525, 0.5),
                                       RS_Vector(1.7071067811865475, 0.5)}, 1e-6);

    LC_SplinePointsData peakData{false, false};
    peakData.useControlPoints = true;
    peakData.controlPoints = {{0, 0}, {1, 2}, {2, 0}};
    LC_SplinePoints pointsPeak(nullptr, peakData);
    pointsPeak.update();
    const auto pointHits = distinctHits(LC_SplinePoints::getIntersection(&pointsPeak, &peakInsert));
    const auto pointPublished = distinctHits(RS_Information::getIntersection(&pointsPeak, &peakInsert, true));
    REQUIRE(pointHits.size() == 2);
    REQUIRE(pointPublished.size() == 2);
    CHECK(pointHits[0].distanceTo(RS_Vector(0.2928932188134525, 0.5)) <= 1e-6);
    CHECK(pointHits[1].distanceTo(RS_Vector(1.7071067811865475, 0.5)) <= 1e-6);

    auto* exteriorBlock = new RS_Block(&graphic, RS_BlockData(QStringLiteral("spline-insert-exterior"),
                                                             RS_Vector{0, 0}, false));
    exteriorBlock->addEntity(new RS_Line(exteriorBlock, RS_Vector{-1, 1.6}, RS_Vector{3, 1.6}));
    REQUIRE(graphic.addBlock(exteriorBlock));
    RS_Insert exterior(&graphic, RS_InsertData(QStringLiteral("spline-insert-exterior"), RS_Vector{0, 0},
                                              RS_Vector{1, 1}, 0, 1, 1, RS_Vector{0, 0}));
    exterior.update();
    requirePublished(cubic, exterior, {}, 1e-6);
}

TEST_CASE("A line intersects a container that holds a spline cache",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Settings::init("LibreCAD", "LibreCAD-tests");
    RS_SYSTEM->init("LibreCAD", "tests", "librecad", "librecad_tests");
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    const RS_Vector first(0.37390096630005892, 1.2);
    const RS_Vector second(1.626099033699941, 1.2);
    const RS_Line crossing(RS_Vector{-1, 1.2}, RS_Vector{3, 1.2});

    RS_EntityContainer container;
    container.addEntity(cubic.clone());
    CHECK(container.isPointOnEntity(first, 1e-4));
    const auto containerHits = distinctHits(RS_Information::getIntersection(&crossing, &container, true));
    REQUIRE(containerHits.size() == 2);
    CHECK(containerHits[0].distanceTo(first) <= 1e-6);
    CHECK(containerHits[1].distanceTo(second) <= 1e-6);

    const auto captured = LC_OffsetSourceGeometry::capture(cubic);
    REQUIRE(captured);
    RS_Spline cache = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cache.update();
    auto native = LC_OffsetCurve::adoptTrimmed(cache, *captured, 0.25, 1e-4);
    REQUIRE(native);
    RS_EntityContainer offsetContainer;
    offsetContainer.addEntity(native->clone());
    CHECK(offsetContainer.isPointOnEntity(first, 1e-4));
    const auto offsetHits = distinctHits(RS_Information::getIntersection(&crossing, &offsetContainer, true));
    REQUIRE(offsetHits.size() == 2);
    CHECK(offsetHits[0].distanceTo(first) <= 1e-6);
    CHECK(offsetHits[1].distanceTo(second) <= 1e-6);

    RS_Hatch hatch(nullptr, RS_HatchData(true, 1.0, 0.0, "SOLID"));
    auto* loop = new RS_EntityContainer(&hatch);
    loop->addEntity(cubic.clone());
    loop->addEntity(new RS_Line(loop, RS_Vector{2, 0}, RS_Vector{3, -1}));
    loop->addEntity(new RS_Line(loop, RS_Vector{3, -1}, RS_Vector{-1, -1}));
    loop->addEntity(new RS_Line(loop, RS_Vector{-1, -1}, RS_Vector{0, 0}));
    hatch.addEntity(loop);
    hatch.update();
    CHECK(hatch.isPointOnEntity(first, 1e-4));
    const auto hatchHits = distinctHits(RS_Information::getIntersection(&crossing, &hatch, true));
    REQUIRE(hatchHits.size() == 2);
    CHECK(hatchHits[0].distanceTo(first) <= 1e-6);
    CHECK(hatchHits[1].distanceTo(second) <= 1e-6);

    RS_Graphic graphic;
    graphic.initForNewDocument();
    auto* block = new RS_Block(&graphic, RS_BlockData(QStringLiteral("spline-cache-insert"), RS_Vector{0, 0}, false));
    block->addEntity(cubic.clone());
    REQUIRE(graphic.addBlock(block));
    RS_Insert insert(&graphic, RS_InsertData(QStringLiteral("spline-cache-insert"), RS_Vector{0, 0},
                                            RS_Vector{1, 1}, 0, 1, 1, RS_Vector{0, 0}));
    insert.update();
    CHECK(insert.isPointOnEntity(first, 1e-4));
    const auto insertHits = distinctHits(RS_Information::getIntersection(&crossing, &insert, true));
    REQUIRE(insertHits.size() == 2);
    CHECK(insertHits[0].distanceTo(first) <= 1e-6);
    CHECK(insertHits[1].distanceTo(second) <= 1e-6);

    RS_Graphic drawing;
    drawing.initForNewDocument();
    drawing.addEntity(cubic.clone());
    CHECK(drawing.isPointOnEntity(first, 1e-4));
    const auto drawingHits = distinctHits(RS_Information::getIntersection(&crossing, &drawing, true));
    REQUIRE(drawingHits.size() == 2);
    CHECK(drawingHits[0].distanceTo(first) <= 1e-6);
    CHECK(drawingHits[1].distanceTo(second) <= 1e-6);

    RS_Block cacheBlock(nullptr, RS_BlockData(QStringLiteral("spline-cache-block"), RS_Vector{0, 0}, false));
    cacheBlock.addEntity(cubic.clone());
    CHECK(cacheBlock.isPointOnEntity(first, 1e-4));
    const auto blockHits = distinctHits(RS_Information::getIntersection(&crossing, &cacheBlock, true));
    REQUIRE(blockHits.size() == 2);
    CHECK(blockHits[0].distanceTo(first) <= 1e-6);
    CHECK(blockHits[1].distanceTo(second) <= 1e-6);

    RS_EntityContainer exterior;
    RS_Spline exteriorSpline = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    exteriorSpline.update();
    exterior.addEntity(exteriorSpline.clone());
    const RS_Line outside(RS_Vector{-1, 1.6}, RS_Vector{3, 1.6});
    CHECK(RS_Information::getIntersection(&outside, &exterior, true).empty());

    RS_Graphic snapDrawing;
    snapDrawing.initForNewDocument();
    snapDrawing.addEntity(cubic.clone());
    snapDrawing.addEntity(crossing.clone());
    RS_Entity* nearest = nullptr;
    RS_Entity* other = nullptr;
    const RS_Vector snapped = snapDrawing.getNearestIntersection(first, nullptr, &nearest, &other);
    REQUIRE(snapped.valid);
    CHECK(snapped.distanceTo(first) <= 1e-6);
    CHECK(std::abs(snapped.x - 0.374896) > 5e-4);
    REQUIRE(nearest != nullptr);
    REQUIRE(other != nullptr);
    CHECK((nearest->rtti() == RS2::EntitySpline || other->rtti() == RS2::EntitySpline));
}

TEST_CASE("A curve intersects an offset curve on the spline cache",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    const RS_Vector first(0.37390096630005892, 1.2);
    const RS_Vector second(1.626099033699941, 1.2);

    const auto captured = LC_OffsetSourceGeometry::capture(cubic);
    REQUIRE(captured);
    RS_Spline cache = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cache.update();
    auto native = LC_OffsetCurve::adoptTrimmed(cache, *captured, 0.25, 1e-4);
    REQUIRE(native);
    REQUIRE(native->rtti() == RS2::EntityOffsetCurve);
    REQUIRE(native->validate());

    const RS_Line crossing(RS_Vector{-1, 1.2}, RS_Vector{3, 1.2});
    requirePublished(cubic, crossing, {first, second}, 1e-6);
    CHECK(native->usesCurveIntersection(&crossing));
    requirePublished(*native, crossing, {first, second}, 1e-6);
    CHECK(cubic.usesCurveIntersection(native.get()));

    LC_SplinePointsData chordData{false, false};
    chordData.useControlPoints = true;
    chordData.controlPoints = {{-1, 1.2}, {3, 1.2}};
    LC_SplinePoints chord(nullptr, chordData);
    chord.update();
    const auto pointHits = distinctHits(LC_SplinePoints::getIntersection(&chord, native.get()));
    const auto pointPublished = distinctHits(RS_Information::getIntersection(&chord, native.get(), true));
    REQUIRE(pointHits.size() == 2);
    REQUIRE(pointPublished.size() == 2);
    CHECK(pointHits[0].distanceTo(first) <= 1e-6);
    CHECK(pointHits[1].distanceTo(second) <= 1e-6);

    const RS_Line exterior(RS_Vector{-1, 1.6}, RS_Vector{3, 1.6});
    requirePublished(*native, exterior, {}, 1e-6);
}

TEST_CASE("A spline intersects a finite parabola or hyperbola on the span",
          "[RS_Spline][intersection][spline-intersect]") {
    const LC_ParabolaData parabolaData({RS_Vector{-1, 0.25}, RS_Vector{0, -0.25}, RS_Vector{1, 0.25}});
    REQUIRE(parabolaData.isValid());
    const LC_Parabola parabola(nullptr, parabolaData);

    RS_Spline chord = makeSpline(2, {{-2, 0.1}, {0, 0.1}, {2, 0.1}}, {0, 0, 0, 1, 1, 1});
    chord.update();
    const double abscissa = std::sqrt(0.4);
    requirePublished(chord, parabola, {RS_Vector(-abscissa, 0.1), RS_Vector(abscissa, 0.1)}, 1e-6);

    RS_Spline exterior = makeSpline(2, {{-2, 0.3}, {0, 0.3}, {2, 0.3}}, {0, 0, 0, 1, 1, 1});
    exterior.update();
    requirePublished(exterior, parabola, {}, 1e-6);

    const RS_Spline peak = quadraticPeak();
    requirePublished(peak, parabola, {RS_Vector(0, 0)}, 1e-6);
    CHECK_FALSE(parabola.isPointOnEntity(RS_Vector(1.6, 0.64), 1e-6));

    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    requirePublished(cubic, parabola, {RS_Vector(0, 0)}, 1e-6);
    CHECK_FALSE(parabola.isPointOnEntity(RS_Vector(1.8445420032585624, 0.8505838004462785), 1e-6));

    const LC_Hyperbola hyperbola(nullptr, LC_HyperbolaData({0, 0}, {2, 0}, 0.5, -1.0, 1.0, false));
    REQUIRE(hyperbola.isValid());
    RS_Spline cross = makeSpline(2, {{2, 0.75}, {3, 0.75}, {4, 0.75}}, {0, 0, 0, 1, 1, 1});
    cross.update();
    requirePublished(cross, hyperbola, {RS_Vector(2.5, 0.75)}, 1e-6);

    RS_Spline left = makeSpline(2, {{-4, 0.75}, {-3, 0.75}, {-2, 0.75}}, {0, 0, 0, 1, 1, 1});
    left.update();
    requirePublished(left, hyperbola, {}, 1e-6);

    RS_SplineData closedData(2, true);
    closedData.controlPoints = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    closedData.weights = {1, 1, 1, 1};
    RS_Spline closed(nullptr, closedData);
    closed.update();
    const auto closedHits = distinctHits(closed.getIntersection(&parabola));
    REQUIRE(closedHits.size() == 2);
    for (const RS_Vector& hit : closedHits) {
        requireResidual(closed, parabola, hit, 1e-6);
        CHECK(std::abs(hit.x) == Approx(0.983305).margin(1e-5));
    }
    CHECK(RS_Information::getIntersection(&closed, &parabola, true).size() == 2);
}

TEST_CASE("A spline nearest point stays on the curve",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    const RS_Vector query(0.37390096630005892, 1.25);
    const RS_Vector chord(0.398151, 1.22509);
    double distance = RS_MAXDOUBLE;
    const RS_Vector nearest = cubic.getNearestPointOnEntity(query, true, &distance);
    REQUIRE(nearest.valid);
    CHECK(nearest.distanceTo(chord) > 1e-4);
    CHECK(distance == Approx(query.distanceTo(nearest)).margin(1e-9));
    CHECK(cubic.getDistanceToPoint(query) == Approx(distance).margin(1e-9));
    CHECK(cubic.isPointOnEntity(nearest, 1e-6));
    const RS_Vector hit(0.37390096630005892, 1.2);
    CHECK(cubic.getDistanceToPoint(hit) <= 1e-6);
    CHECK(cubic.getNearestPointOnEntity(hit, true).distanceTo(hit) <= 1e-6);

    RS_Settings::init("LibreCAD", "LibreCAD-tests");
    RS_Graphic drawing;
    drawing.initForNewDocument();
    drawing.addEntity(cubic.clone());
    CHECK(drawing.getDistanceToPoint(query) == Approx(distance).margin(1e-9));
    CHECK(drawing.getNearestPointOnEntity(query, true).distanceTo(nearest) <= 1e-6);
}

TEST_CASE("A spline middle point stays on the curve",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    const RS_Vector middle = cubic.getMiddlePoint();
    REQUIRE(middle.valid);
    CHECK(middle.distanceTo(RS_Vector(1.0, 1.5)) <= 1e-6);
    CHECK(cubic.isPointOnEntity(middle, 1e-6));
    CHECK(cubic.getDistanceToPoint(middle) <= 1e-6);
    double distance = RS_MAXDOUBLE;
    const RS_Vector nearestMiddle = cubic.getNearestMiddle(middle, &distance, 1);
    REQUIRE(nearestMiddle.valid);
    CHECK(nearestMiddle.distanceTo(middle) <= 1e-6);
    CHECK(distance <= 1e-6);

    RS_Spline cache(nullptr, cubic.getData());
    cache.update();
    const auto captured = LC_OffsetSourceGeometry::capture(cubic);
    REQUIRE(captured.has_value());
    const auto offset = LC_OffsetCurve::adoptTrimmed(cache, *captured, 0.25, 1e-4);
    REQUIRE(offset);
    const RS_Vector offsetMiddle = offset->getMiddlePoint();
    REQUIRE(offsetMiddle.valid);
    CHECK(offset->isPointOnEntity(offsetMiddle, 1e-4));
    CHECK(offset->getDistanceToPoint(offsetMiddle) <= 1e-4);
}

TEST_CASE("A spline length follows the curve",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    double chordLength = 0.0;
    for (const RS_Entity* child : cubic) {
        REQUIRE(child != nullptr);
        chordLength += child->getLength();
    }
    double sampleLength = 0.0;
    RS_Vector previous = cubic.getPointAt(0.0);
    for (int i = 1; i <= 20000; ++i) {
        const RS_Vector point = cubic.getPointAt(double(i) / 20000.0);
        sampleLength += previous.distanceTo(point);
        previous = point;
    }
    const double length = cubic.getLength();
    CHECK(chordLength == Approx(3.99847).margin(1e-5));
    CHECK(length > chordLength + 1e-4);
    CHECK(length == Approx(sampleLength).margin(1e-4));

    RS_Settings::init("LibreCAD", "LibreCAD-tests");
    RS_Graphic drawing;
    drawing.initForNewDocument();
    drawing.addEntity(cubic.clone());
    CHECK(drawing.getLength() == Approx(length).margin(1e-9));

    RS_Spline cache(nullptr, cubic.getData());
    cache.update();
    const auto captured = LC_OffsetSourceGeometry::capture(cubic);
    REQUIRE(captured.has_value());
    const auto offset = LC_OffsetCurve::adoptTrimmed(cache, *captured, 0.25, 1e-4);
    REQUIRE(offset);
    CHECK(offset->getLength() == Approx(length).margin(1e-9));
}

namespace {
double angleGap(const double left, const double right) {
    double gap = std::fmod(left - right, 2.0 * M_PI);
    if (gap > M_PI) {
        gap -= 2.0 * M_PI;
    }
    if (gap < -M_PI) {
        gap += 2.0 * M_PI;
    }
    return std::abs(gap);
}
}

TEST_CASE("A spline endpoint direction follows the curve",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    REQUIRE(cubic.count() > 0);
    const RS_Entity* first = cubic.entityAt(0);
    const RS_Entity* last = cubic.entityAt(cubic.count() - 1);
    REQUIRE(first != nullptr);
    REQUIRE(last != nullptr);
    const RS_Vector start = cubic.getPointAt(0.0);
    const RS_Vector nearStart = cubic.getPointAt(1e-6);
    const RS_Vector end = cubic.getPointAt(1.0);
    const RS_Vector nearEnd = cubic.getPointAt(1.0 - 1e-6);
    CHECK(angleGap(cubic.getDirection1(), 0.0) > 1e-3);
    CHECK(angleGap(cubic.getDirection1(), start.angleTo(nearStart)) <= 1e-4);
    CHECK(angleGap(cubic.getDirection2(), end.angleTo(nearEnd)) <= 1e-4);
    CHECK(angleGap(cubic.getDirection1(), first->getDirection1()) > 1e-3);
    CHECK(angleGap(cubic.getDirection2(), last->getDirection2()) > 1e-3);

    RS_Spline bent = makeSpline(3, {{0, 0}, {2, 0}, {2, 2}, {0, 2}}, {0, 0, 0, 0, 1, 1, 1, 1});
    bent.update();
    REQUIRE(bent.count() > 0);
    const RS_Entity* bentFirst = bent.entityAt(0);
    REQUIRE(bentFirst != nullptr);
    CHECK(angleGap(bent.getDirection1(), bent.getPointAt(0.0).angleTo(bent.getPointAt(1e-6))) <= 1e-4);
    CHECK(angleGap(bent.getDirection2(), bent.getPointAt(1.0).angleTo(bent.getPointAt(1.0 - 1e-6))) <= 1e-4);
    CHECK(angleGap(bent.getDirection1(), bentFirst->getDirection1()) > 1e-3);

    RS_Spline cache(nullptr, cubic.getData());
    cache.update();
    const auto captured = LC_OffsetSourceGeometry::capture(cubic);
    REQUIRE(captured.has_value());
    const auto offset = LC_OffsetCurve::adoptTrimmed(cache, *captured, 0.25, 1e-4);
    REQUIRE(offset);
    CHECK(angleGap(offset->getDirection1(), cubic.getDirection1()) <= 1e-9);
    CHECK(angleGap(offset->getDirection2(), cubic.getDirection2()) <= 1e-9);

    RS_Spline closed(nullptr, RS_SplineData(3, false));
    for (const RS_Vector& point : {RS_Vector{0, 0}, RS_Vector{40, -10}, RS_Vector{60, 30},
                                   RS_Vector{20, 50}, RS_Vector{-15, 25}}) {
        closed.addControlPoint(point);
    }
    closed.setClosed(true);
    closed.update();
    REQUIRE(closed.validate());
    REQUIRE(closed.isClosed());
    double t0 = 0.0;
    double t1 = 0.0;
    REQUIRE(closed.getParameterDomain(t0, t1));
    const double step = (t1 - t0) * 1e-6;
    CHECK(angleGap(closed.getDirection1(),
                   closed.getPointAt(t0).angleTo(closed.getPointAt(t0 + step))) <= 1e-4);
    CHECK(angleGap(closed.getDirection2(),
                   closed.getPointAt(t1).angleTo(closed.getPointAt(t1 - step))) <= 1e-4);
}

TEST_CASE("A spline tangent follows the curve",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    REQUIRE(cubic.count() > 0);
    const RS_Entity* first = cubic.entityAt(0);
    REQUIRE(first != nullptr);

    const RS_Vector start = cubic.getPointAt(0.0);
    const RS_Vector middle = cubic.getPointAt(0.5);
    const RS_Vector end = cubic.getPointAt(1.0);
    const RS_Vector startTangent = cubic.getTangentDirection(start);
    const RS_Vector middleTangent = cubic.getTangentDirection(middle);
    const RS_Vector endTangent = cubic.getTangentDirection(end);
    REQUIRE(startTangent.valid);
    REQUIRE(middleTangent.valid);
    REQUIRE(endTangent.valid);
    CHECK(angleGap(startTangent.angle(), start.angleTo(cubic.getPointAt(1e-6))) <= 1e-4);
    CHECK(angleGap(middleTangent.angle(), cubic.getPointAt(0.5 - 1e-6).angleTo(cubic.getPointAt(0.5 + 1e-6))) <= 1e-4);
    CHECK(angleGap(endTangent.angle(), cubic.getPointAt(1.0 - 1e-6).angleTo(end)) <= 1e-4);
    CHECK(angleGap(middleTangent.angle(), first->getTangentDirection(middle).angle()) > 1e-3);

    const RS_Vector offCurve(0.37390096630005892, 1.25);
    const RS_Vector nearest = cubic.getNearestPointOnEntity(offCurve, true);
    REQUIRE(nearest.valid);
    const RS_Vector offTangent = cubic.getTangentDirection(offCurve);
    REQUIRE(offTangent.valid);
    // A query beside the curve uses the tangent at the nearest curve point.
    CHECK(offTangent.angle() == Approx(cubic.getTangentDirection(nearest).angle()).margin(1e-9));

    RS_Spline cache(nullptr, cubic.getData());
    cache.update();
    const auto captured = LC_OffsetSourceGeometry::capture(cubic);
    REQUIRE(captured.has_value());
    const auto offset = LC_OffsetCurve::adoptTrimmed(cache, *captured, 0.25, 1e-4);
    REQUIRE(offset);
    const RS_Vector offsetMiddle = offset->getPointAt(0.5);
    const RS_Vector offsetTangent = offset->getTangentDirection(offsetMiddle);
    REQUIRE(offsetTangent.valid);
    CHECK(angleGap(offsetTangent.angle(),
                   offset->getPointAt(0.5 - 1e-6).angleTo(offset->getPointAt(0.5 + 1e-6))) <= 1e-4);

    CHECK_FALSE(cubic.getTangentDirection(RS_Vector(false)).valid);
}

TEST_CASE("A spline area follows the curve",
          "[RS_Spline][intersection][spline-intersect]") {
    RS_Spline cubic = makeSpline(3, {{0, 0}, {0, 2}, {2, 2}, {2, 0}}, {0, 0, 0, 0, 1, 1, 1, 1});
    cubic.update();
    double chordArea = 0.0;
    for (const RS_Entity* child : cubic) {
        REQUIRE(child != nullptr);
        chordArea += child->areaLineIntegral();
    }
    double sampleArea = 0.0;
    RS_Vector previous = cubic.getPointAt(0.0);
    for (int i = 1; i <= 20000; ++i) {
        const RS_Vector point = cubic.getPointAt(double(i) / 20000.0);
        sampleArea += 0.5 * (point.y - previous.y) * (previous.x + point.x);
        previous = point;
    }
    const double area = cubic.areaLineIntegral();
    CHECK(chordArea == Approx(-2.396095).margin(1e-5));
    CHECK(area < 0.0);
    CHECK(area == Approx(sampleArea).margin(1e-4));
    CHECK(std::abs(area - chordArea) > 1e-4);

    RS_Settings::init("LibreCAD", "LibreCAD-tests");
    RS_Graphic drawing;
    drawing.initForNewDocument();
    drawing.addEntity(cubic.clone());
    CHECK(drawing.areaLineIntegral() == Approx(std::abs(area)).margin(1e-9));

    RS_Spline cache(nullptr, cubic.getData());
    cache.update();
    const auto captured = LC_OffsetSourceGeometry::capture(cubic);
    REQUIRE(captured.has_value());
    const auto offset = LC_OffsetCurve::adoptTrimmed(cache, *captured, 0.25, 1e-4);
    REQUIRE(offset);
    CHECK(offset->areaLineIntegral() == Approx(area).margin(1e-9));

    RS_Spline closed(nullptr, RS_SplineData(3, false));
    for (const RS_Vector& point : {RS_Vector{0, 0}, RS_Vector{40, -10}, RS_Vector{60, 30},
                                   RS_Vector{20, 50}, RS_Vector{-15, 25}}) {
        closed.addControlPoint(point);
    }
    closed.setClosed(true);
    closed.update();
    REQUIRE(closed.validate());
    double t0 = 0.0;
    double t1 = 0.0;
    REQUIRE(closed.getParameterDomain(t0, t1));
    double closedSample = 0.0;
    RS_Vector closedPrevious = closed.getPointAt(t0);
    for (int i = 1; i <= 20000; ++i) {
        const RS_Vector point = closed.getPointAt(t0 + (t1 - t0) * double(i) / 20000.0);
        closedSample += 0.5 * (point.y - closedPrevious.y) * (closedPrevious.x + point.x);
        closedPrevious = point;
    }
    CHECK(closed.areaLineIntegral() == Approx(closedSample).margin(1e-3));
}
