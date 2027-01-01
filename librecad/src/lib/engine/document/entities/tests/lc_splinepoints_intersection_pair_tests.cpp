/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// Spline-points pair intersections: tangent, shallow secant, exterior miss,
// and a chord that crosses a quadratic while missing both control edges.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "lc_curvejet.h"
#include "lc_splinebuilders.h"
#include "rs_information.h"

using Catch::Approx;

namespace {

std::vector<RS_Vector> sortedHits(RS_VectorSolutions hits) {
    std::vector<RS_Vector> points;
    for (const RS_Vector& hit : hits) {
        if (!hit.valid) {
            continue;
        }
        const bool duplicate = std::any_of(points.begin(), points.end(), [&](const RS_Vector& kept) {
            return kept.distanceTo(hit) <= 1e-9;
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

void checkHits(const LC_SplinePoints& a, const LC_SplinePoints& b, const std::vector<RS_Vector>& expected) {
    const auto direct = sortedHits(LC_SplinePoints::getIntersection(&a, &b));
    const auto reversed = sortedHits(LC_SplinePoints::getIntersection(&b, &a));
    const auto published = sortedHits(RS_Information::getIntersection(&a, &b, true));
    REQUIRE(direct.size() == expected.size());
    REQUIRE(reversed.size() == expected.size());
    REQUIRE(published.size() == expected.size());
    for (size_t i = 0; i < expected.size(); ++i) {
        CHECK(direct[i].x == Approx(expected[i].x).margin(1e-9));
        CHECK(direct[i].y == Approx(expected[i].y).margin(1e-9));
        CHECK(reversed[i].distanceTo(expected[i]) <= 1e-9);
        CHECK(published[i].distanceTo(expected[i]) <= 1e-9);
        CHECK(a.getDistanceToPoint(direct[i]) <= 1e-8);
        CHECK(b.getDistanceToPoint(direct[i]) <= 1e-8);
        CHECK(a.isPointOnEntity(direct[i], 1e-8));
        CHECK(b.isPointOnEntity(direct[i], 1e-8));
    }
}

LC_SplinePoints shifted(const std::vector<RS_Vector>& controls, const RS_Vector& delta, const double scale) {
    std::vector<RS_Vector> moved;
    moved.reserve(controls.size());
    for (const RS_Vector& point : controls) {
        moved.push_back(delta + point * scale);
    }
    return fromControlPoints(moved);
}

} // namespace

TEST_CASE("Spline-points pairs keep tangent, secant and exterior intersections",
          "[spline][LC_SplinePoints][intersection][spline-pair]") {
    const auto quad = fromControlPoints({{0, 0}, {1, 2}, {2, 0}});
    const auto inverted = fromControlPoints({{0, 1}, {1, -1}, {2, 1}});
    const double left = (2.0 - std::sqrt(2.0)) / 2.0;
    const double right = (2.0 + std::sqrt(2.0)) / 2.0;
    const double height = 4.0 * (left / 2.0) * (1.0 - left / 2.0);
    checkHits(quad, inverted, {{left, height}, {right, height}});

    const auto tangent = fromControlPoints({{0, 2}, {1, 0}, {2, 2}});
    checkHits(quad, tangent, {{1, 1}});

    const double drop = 1e-4;
    const auto secant = fromControlPoints({{-1, 1.0 - drop}, {3, 1.0 - drop}});
    const double half = std::sqrt(drop);
    checkHits(quad, secant, {{1.0 - half, 1.0 - drop}, {1.0 + half, 1.0 - drop}});

    const auto exterior = fromControlPoints({{-1, 1.1}, {3, 1.1}});
    CHECK(sortedHits(LC_SplinePoints::getIntersection(&quad, &exterior)).empty());
    CHECK(sortedHits(RS_Information::getIntersection(&quad, &exterior, true)).empty());
}

TEST_CASE("A spline-points chord that misses both control edges still intersects",
          "[spline][LC_SplinePoints][intersection][spline-pair]") {
    const auto quad = fromControlPoints({{0, 0}, {1, 2}, {2, 0}});
    const auto chord = fromControlPoints({{1, 0.5}, {1, 0.8}, {1, 1.2}});
    checkHits(quad, chord, {{1, 1}});

    const auto reversed = fromControlPoints({{2, 0}, {1, 2}, {0, 0}});
    checkHits(reversed, chord, {{1, 1}});

    const RS_Vector origin{1e6, -2e6};
    const auto movedQuad = shifted({{0, 0}, {1, 2}, {2, 0}}, origin, 1.0);
    const auto movedChord = shifted({{1, 0.5}, {1, 0.8}, {1, 1.2}}, origin, 1.0);
    checkHits(movedQuad, movedChord, {{origin.x + 1, origin.y + 1}});

    const auto scaledQuad = shifted({{0, 0}, {1, 2}, {2, 0}}, {0, 0}, 1e3);
    const auto scaledChord = shifted({{1, 0.5}, {1, 0.8}, {1, 1.2}}, {0, 0}, 1e3);
    checkHits(scaledQuad, scaledChord, {{1e3, 1e3}});
}

TEST_CASE("Nearest point on a spline-points quadratic recovers an interior locus point",
          "[spline][LC_SplinePoints][nearest-parameter][spline-pair]") {
    const auto quad = fromControlPoints({{0, 0}, {1, 2}, {2, 0}});
    const double t = (2.0 - std::sqrt(2.0)) / 4.0;
    LC_CurveJet jet;
    REQUIRE(quad.tryEvaluateJet(t, LC_CurveEvaluationSide::Right, jet));
    double distance = -1.0;
    const RS_Vector nearest = quad.getNearestPointOnEntity(jet.point, true, &distance);
    REQUIRE(nearest.valid);
    CHECK(nearest.distanceTo(jet.point) <= 1e-9);
    CHECK(distance <= 1e-9);
}
