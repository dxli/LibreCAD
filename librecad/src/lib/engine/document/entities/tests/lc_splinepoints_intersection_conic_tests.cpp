/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// Curved spline-points intersections with full circles and ellipses.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "lc_splinebuilders.h"
#include "rs_circle.h"
#include "rs_ellipse.h"
#include "rs_information.h"

using Catch::Approx;

namespace {

std::vector<RS_Vector> distinctHits(RS_VectorSolutions hits) {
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

void checkPublished(const LC_SplinePoints& spline, const RS_Entity& conic,
                    const std::vector<RS_Vector>& expected, const double margin) {
    const auto direct = distinctHits(spline.getQuadraticIntersect(&conic));
    const auto dispatched = distinctHits(LC_SplinePoints::getIntersection(&spline, &conic));
    const auto published = distinctHits(RS_Information::getIntersection(&spline, &conic, true));
    const auto reversed = distinctHits(RS_Information::getIntersection(&conic, &spline, true));
    REQUIRE(direct.size() == expected.size());
    REQUIRE(dispatched.size() == expected.size());
    REQUIRE(published.size() == expected.size());
    REQUIRE(reversed.size() == expected.size());
    REQUIRE(spline.getQuadraticIntersect(&conic).size() == expected.size());
    for (size_t i = 0; i < expected.size(); ++i) {
        CHECK(direct[i].distanceTo(expected[i]) <= margin);
        CHECK(published[i].distanceTo(expected[i]) <= margin);
        CHECK(reversed[i].distanceTo(expected[i]) <= margin);
        CHECK(spline.getDistanceToPoint(direct[i]) <= margin);
        CHECK(conic.getDistanceToPoint(direct[i]) <= margin);
        CHECK(spline.isPointOnEntity(direct[i], std::max(margin, 1e-8)));
        CHECK(conic.isPointOnEntity(direct[i], std::max(margin, 1e-8)));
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

std::vector<RS_Vector> circleSecantHits(const double drop) {
    const double radius = 1.0 - drop;
    const double constant = 1.0 - radius * radius;
    const double discriminant = std::sqrt(std::max(0.0, 1.0 - 4.0 * constant));
    const double high = 0.5 * (1.0 + discriminant);
    const double low = 0.5 * (1.0 - discriminant);
    std::vector<RS_Vector> hits;
    for (double squared : {low, high}) {
        const double axis = std::sqrt(std::max(0.0, squared));
        for (double sign : {-1.0, 1.0}) {
            const double u = sign * axis;
            hits.push_back({1.0 + u, 1.0 - u * u});
        }
    }
    std::sort(hits.begin(), hits.end(), [](const RS_Vector& a, const RS_Vector& b) {
        return a.x < b.x;
    });
    return hits;
}

} // namespace

TEST_CASE("Curved spline-points keep distinct circle crossings and a tangent",
          "[spline][LC_SplinePoints][intersection][spline-conic]") {
    const auto quad = fromControlPoints({{0, 0}, {1, 2}, {2, 0}});
    const RS_Circle circle(nullptr, RS_CircleData({1, 0}, 1));
    checkPublished(quad, circle, {{0, 0}, {1, 1}, {2, 0}}, 1e-9);

    const auto reversed = fromControlPoints({{2, 0}, {1, 2}, {0, 0}});
    checkPublished(reversed, circle, {{0, 0}, {1, 1}, {2, 0}}, 1e-9);

    const auto secant = circleSecantHits(1e-4);
    const RS_Circle smaller(nullptr, RS_CircleData({1, 0}, 1.0 - 1e-4));
    checkPublished(quad, smaller, secant, 1e-8);

    const RS_Circle exterior(nullptr, RS_CircleData({1, 0}, 0.5));
    CHECK(distinctHits(quad.getQuadraticIntersect(&exterior)).empty());
    CHECK(distinctHits(RS_Information::getIntersection(&quad, &exterior, true)).empty());
}

TEST_CASE("Curved spline-points circle intersections survive translation and scale",
          "[spline][LC_SplinePoints][intersection][spline-conic]") {
    const std::vector<RS_Vector> controls{{0, 0}, {1, 2}, {2, 0}};
    const RS_Vector origin{1e6, -2e6};
    const auto moved = shifted(controls, origin, 1.0);
    const RS_Circle movedCircle(nullptr, RS_CircleData(origin + RS_Vector{1, 0}, 1));
    checkPublished(moved, movedCircle,
                   {origin + RS_Vector{0, 0}, origin + RS_Vector{1, 1}, origin + RS_Vector{2, 0}},
                   1e-8);

    const auto scaled = shifted(controls, {0, 0}, 1e3);
    const RS_Circle scaledCircle(nullptr, RS_CircleData({1e3, 0}, 1e3));
    checkPublished(scaled, scaledCircle, {{0, 0}, {1e3, 1e3}, {2e3, 0}}, 1e-6);
}

TEST_CASE("Curved spline-points keep a single ellipse tangent and a shallow secant",
          "[spline][LC_SplinePoints][intersection][spline-conic]") {
    const auto quad = fromControlPoints({{0, 0}, {1, 2}, {2, 0}});
    RS_EllipseData tangentData{{1, 0}, {2, 0}, 0.5, 0, 0, false};
    const RS_Ellipse tangent(nullptr, tangentData);
    checkPublished(quad, tangent, {{1, 1}}, 1e-9);

    const auto reversed = fromControlPoints({{2, 0}, {1, 2}, {0, 0}});
    checkPublished(reversed, tangent, {{1, 1}}, 1e-9);

    RS_EllipseData exteriorData{{1, 0}, {0.4, 0}, 1.0, 0, 0, false};
    const RS_Ellipse exterior(nullptr, exteriorData);
    CHECK(distinctHits(quad.getQuadraticIntersect(&exterior)).empty());

    const double minor = 1.0 - 1e-4;
    RS_EllipseData secantData{{1, 0}, {2, 0}, minor / 2.0, 0, 0, false};
    const RS_Ellipse secant(nullptr, secantData);
    const auto hits = distinctHits(quad.getQuadraticIntersect(&secant));
    REQUIRE(hits.size() == 2);
    CHECK(hits[0].x < 1.0);
    CHECK(hits[1].x > 1.0);
    for (const RS_Vector& hit : hits) {
        CHECK(quad.getDistanceToPoint(hit) <= 1e-8);
        CHECK(secant.getDistanceToPoint(hit) <= 1e-8);
        CHECK(hit.y == Approx(1.0).margin(1e-3));
    }
    CHECK(distinctHits(RS_Information::getIntersection(&quad, &secant, true)).size() == 2);

    const RS_Vector origin{1e6, -2e6};
    const auto moved = shifted({{0, 0}, {1, 2}, {2, 0}}, origin, 1.0);
    RS_EllipseData movedData{origin + RS_Vector{1, 0}, {2, 0}, 0.5, 0, 0, false};
    const RS_Ellipse movedEllipse(nullptr, movedData);
    checkPublished(moved, movedEllipse, {origin + RS_Vector{1, 1}}, 1e-8);
}

TEST_CASE("A multi-span spline-points curve keeps distinct full-circle crossings",
          "[spline][LC_SplinePoints][intersection][spline-conic]") {
    const auto multi = fromControlPoints({{0, 0}, {1, 2}, {2, 0}, {3, 2}, {4, 0}});
    const RS_Circle circle(nullptr, RS_CircleData({1, 0}, 1));
    const auto hits = distinctHits(multi.getQuadraticIntersect(&circle));
    REQUIRE(hits.size() == 4);
    REQUIRE(multi.getQuadraticIntersect(&circle).size() == 4);
    CHECK(hits.front().distanceTo({0, 0}) <= 1e-9);
    for (const RS_Vector& hit : hits) {
        CHECK(multi.getDistanceToPoint(hit) <= 1e-8);
        CHECK(circle.getDistanceToPoint(hit) <= 1e-8);
        CHECK(multi.isPointOnEntity(hit, 1e-8));
        CHECK(circle.isPointOnEntity(hit, 1e-8));
    }
    CHECK(distinctHits(RS_Information::getIntersection(&multi, &circle, true)).size() == 4);
    CHECK(distinctHits(RS_Information::getIntersection(&circle, &multi, true)).size() == 4);
}
