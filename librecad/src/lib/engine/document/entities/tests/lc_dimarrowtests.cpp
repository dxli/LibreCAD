/*
 * ********************************************************************************
 * This file is part of the LibreCAD project, a 2D CAD program
 *
 * Copyright (C) 2026 LibreCAD.org
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 * ********************************************************************************
 */

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <memory>
#include <tuple>
#include <vector>

#include "lc_arrow_box.h"
#include "lc_arrow_circle.h"
#include "lc_arrow_datum.h"
#include "lc_arrow_dot.h"
#include "lc_arrow_headclosed.h"
#include "lc_arrow_headclosed_blank.h"
#include "lc_arrow_integral.h"
#include "lc_arrow_none.h"
#include "lc_arrow_tick.h"
#include "rs_dimaligned.h"
#include "rs_layer.h"
#include "rs_pen.h"
#include "lc_arrow_headopen.h"
#include "lc_offsetcurvetransform.h"
#include "rs_solid.h"

namespace {
    // A copy is built from the position and the angle, so it matches the arrow only while its transforms
    // keep the vertices, the position, the angle and the point the stem is drawn to consistent.
    void requireMatchesCopy(const LC_DimArrow& arrow) {
        const std::unique_ptr<RS_Entity> copy{arrow.clone()};
        const auto& copied = static_cast<const LC_DimArrow&>(*copy);
        CHECK(copied.getMin().distanceTo(arrow.getMin()) < 1e-9);
        CHECK(copied.getMax().distanceTo(arrow.getMax()) < 1e-9);
        CHECK(copied.getDimLinePoint().distanceTo(arrow.getDimLinePoint()) < 1e-9);
    }
}

TEST_CASE("LC_DimArrow transforms keep the arrow consistent", "[dimension][arrow]") {
    const double ownAngle = M_PI / 12.;

    SECTION("rotate turns the arrow about the given center") {
        LC_ArrowHeadOpen arrow(nullptr, RS_Vector(10., 0.), 0., 2., ownAngle);
        arrow.rotate(RS_Vector(10., 10.), M_PI / 2.);
        // (10, 0) turns to (20, 10) about (10, 10); the position used to turn about the origin, to (0, 10)
        CHECK(arrow.getPosition().distanceTo(RS_Vector(20., 10.)) < 1e-9);
        CHECK(arrow.getAngle() == Catch::Approx(M_PI / 2.));
        requireMatchesCopy(arrow);
    }

    SECTION("move") {
        LC_ArrowHeadOpen arrow(nullptr, RS_Vector(10., 0.), 0.3, 2., ownAngle);
        arrow.move(RS_Vector(-4., 7.));
        CHECK(arrow.getPosition().distanceTo(RS_Vector(6., 7.)) < 1e-9);
        requireMatchesCopy(arrow);
    }

    SECTION("mirror") {
        LC_ArrowHeadOpen arrow(nullptr, RS_Vector(10., 0.), 0.3, 2., ownAngle);
        // across the line y = x + 5
        arrow.mirror(RS_Vector(0., 5.), RS_Vector(1., 6.));
        CHECK(arrow.getPosition().distanceTo(RS_Vector(-5., 15.)) < 1e-9);
        CHECK(arrow.getAngle() == Catch::Approx(M_PI / 2. - 0.3));
        requireMatchesCopy(arrow);
    }
}

TEST_CASE("Circular dimension arrows retain their radius through uniform scaling",
          "[dimension][arrow][scale]") {
    LC_ArrowCircle circle(nullptr, {3., -2.}, 0.3, 2., LC_ArrowCircle::DOT_BLANK);
    LC_ArrowDot dot(nullptr, {3., -2.}, 0.3, 2., LC_ArrowDot::SMALL);
    for (auto* arrow : {static_cast<LC_DimArrow*>(&circle), static_cast<LC_DimArrow*>(&dot)}) {
        arrow->scale({1., 4.}, {2.5, 2.5});
        CHECK(arrow->getArrowSize() == Catch::Approx(5.));
        arrow->scale({-1., 1.}, {-2., 2.});
        CHECK(arrow->getArrowSize() == Catch::Approx(10.));
        const std::unique_ptr<RS_Entity> clone{arrow->clone()};
        const auto* copied = dynamic_cast<const LC_DimArrow*>(clone.get());
        REQUIRE(copied);
        CHECK(copied->getArrowSize() == Catch::Approx(10.));
    }
}

TEST_CASE("Circular dimension arrow bounds enclose the drawn circle after transforms",
          "[dimension][arrow][circle-bounds]") {
    const auto checkBounds = [](const LC_DimArrow& arrow, double fraction) {
        const RS_Vector center = arrow.getPosition();
        const double radius = std::abs(arrow.getArrowSize()) * fraction;
        CHECK(arrow.getMin().x <= center.x - radius);
        CHECK(arrow.getMin().y <= center.y - radius);
        CHECK(arrow.getMax().x >= center.x + radius);
        CHECK(arrow.getMax().y >= center.y + radius);
    };
    for (const auto subtype : {LC_ArrowCircle::DOT, LC_ArrowCircle::DOT_BLANK,
                               LC_ArrowCircle::ORIGIN_INDICATOR, LC_ArrowCircle::ORIGIN_INDICATOR2}) {
        LC_ArrowCircle arrow(nullptr, {3., 4.}, M_PI / 4., 2., subtype);
        checkBounds(arrow, 0.5);
        arrow.rotate({2., -1.}, 0.37);
        checkBounds(arrow, 0.5);
        arrow.scale({-1., 2.}, {-2., 2.});
        checkBounds(arrow, 0.5);
        arrow.mirror({0., 0.}, {1., 1.});
        checkBounds(arrow, 0.5);
        const std::unique_ptr<RS_Entity> clone{arrow.clone()};
        checkBounds(static_cast<const LC_DimArrow&>(*clone), 0.5);
    }
    for (const auto subtype : {LC_ArrowDot::BLANK, LC_ArrowDot::SMALL}) {
        LC_ArrowDot arrow(nullptr, {3., 4.}, M_PI / 4., 2., subtype);
        const double fraction = subtype == LC_ArrowDot::BLANK ? 0.25 : 0.1;
        checkBounds(arrow, fraction);
        arrow.move({-2., 3.});
        arrow.rotate({2., -1.}, 0.37);
        checkBounds(arrow, fraction);
        arrow.scale({-1., 2.}, {-2., 2.});
        checkBounds(arrow, fraction);
        arrow.mirror({0., 0.}, {1., 1.});
        checkBounds(arrow, fraction);
        const std::unique_ptr<RS_Entity> clone{arrow.clone()};
        checkBounds(static_cast<const LC_DimArrow&>(*clone), fraction);
    }
}

TEST_CASE("LC_ArrowHeadClosed exports the same shape it draws",
          "[dimension][arrow]") {
    const RS_Vector position(10., 5.);
    const double dirAngle = 0.2;
    const double size = 2.;
    const double ownAngle = M_PI / 12.;

    SECTION("filled: one SOLID at the triangle's own vertices") {
        LC_ArrowHeadClosed arrow(nullptr, position, dirAngle, size, ownAngle,
                                 /*filled=*/true);
        auto primitives = arrow.exportPrimitives();
        REQUIRE(primitives.size() == 1);
        const auto *solid = dynamic_cast<RS_Solid *>(primitives.front().get());
        REQUIRE(solid != nullptr);
        // getCorner(2)/(3) alias when a SOLID has only three distinct points.
        CHECK(solid->getCorner(0).distanceTo(solid->getCorner(1)) > 1e-6);
        CHECK(solid->getCorner(1).distanceTo(solid->getCorner(2)) > 1e-6);
        CHECK(solid->getMin().distanceTo(arrow.getMin()) < 1e-9);
        CHECK(solid->getMax().distanceTo(arrow.getMax()) < 1e-9);
    }

    SECTION("unfilled: nothing -- it is a named block (\"Closed\"), not the "
            "blockless default") {
        // Unlike the filled arrow (DIMBLK "", AutoCAD's own default, which
        // never has a block on either side), the unfilled outline is a named
        // arrow type that AutoCAD always stores as an INSERT of its own
        // block. LC_ArrowHeadClosed(filled=false) is only what
        // LC_DimArrowRegistry falls back to while that block is momentarily
        // missing from the drawing; the write side should not hand-draw it
        // and instead let the model-level fix (ensuring the block exists
        // before the dimension regenerates) turn it into an RS_Insert like
        // every other named kind.
        LC_ArrowHeadClosed arrow(nullptr, position, dirAngle, size, ownAngle,
                                 /*filled=*/false);
        CHECK(arrow.exportPrimitives().empty());
    }
}

TEST_CASE("Dimension arrow clones retain transformed display and drawing properties",
          "[dimension][arrow][clone][cached-display]") {
    RS_Layer layer("arrow-cache-layer");
    RS_Pen pen;
    pen.setLineTypeName("ArrowCacheDash");
    const RS_Vector origin{3.0, -2.0};
    const double angle = 0.37, size = 2.0, ownAngle = M_PI / 12.;
    std::vector<std::unique_ptr<LC_DimArrow>> arrows;
    arrows.push_back(std::make_unique<LC_ArrowNone>(nullptr, origin, angle, size));
    arrows.push_back(std::make_unique<LC_ArrowTick>(nullptr, origin, angle, size, true));
    arrows.push_back(std::make_unique<LC_ArrowIntegral>(nullptr, origin, angle, size));
    arrows.push_back(std::make_unique<LC_ArrowHeadOpen>(nullptr, origin, angle, size, ownAngle));
    arrows.push_back(std::make_unique<LC_ArrowCircle>(nullptr, origin, angle, size, LC_ArrowCircle::DOT_BLANK));
    arrows.push_back(std::make_unique<LC_ArrowBox>(nullptr, origin, angle, size, true));
    arrows.push_back(std::make_unique<LC_ArrowDatum>(nullptr, origin, angle, size, false));
    arrows.push_back(std::make_unique<LC_ArrowHeadClosed>(nullptr, origin, angle, size, ownAngle, true));
    arrows.push_back(std::make_unique<LC_ArrowHeadClosedBlank>(nullptr, origin, angle, size, ownAngle));
    arrows.push_back(std::make_unique<LC_ArrowDot>(nullptr, origin, angle, size, LC_ArrowDot::SMALL));
    // Exercise every stored variant of the classes whose appearance depends
    // on a subtype or fill flag, not just the most common default arrow.
    arrows.push_back(std::make_unique<LC_ArrowTick>(nullptr, origin, angle, size, false));
    arrows.push_back(std::make_unique<LC_ArrowCircle>(nullptr, origin, angle, size, LC_ArrowCircle::DOT));
    arrows.push_back(std::make_unique<LC_ArrowCircle>(nullptr, origin, angle, size, LC_ArrowCircle::ORIGIN_INDICATOR));
    arrows.push_back(std::make_unique<LC_ArrowCircle>(nullptr, origin, angle, size, LC_ArrowCircle::ORIGIN_INDICATOR2));
    arrows.push_back(std::make_unique<LC_ArrowBox>(nullptr, origin, angle, size, false));
    arrows.push_back(std::make_unique<LC_ArrowDatum>(nullptr, origin, angle, size, true));
    arrows.push_back(std::make_unique<LC_ArrowHeadClosed>(nullptr, origin, angle, size, ownAngle, false));
    arrows.push_back(std::make_unique<LC_ArrowDot>(nullptr, origin, angle, size, LC_ArrowDot::BLANK));
    for (std::size_t i = 0; i < arrows.size(); ++i) {
        INFO("arrow=" << i);
        auto& source = *arrows[i];
        source.setLayer(&layer);
        source.setPen(pen);
        source.scale({1.0, 2.0}, {2.0, 0.5});
        source.mirror({-1.0, 3.0}, {2.0, 4.0});
        source.move({4.0, -7.0});
        source.setFlag(RS2::FlagSelected);
        REQUIRE(source.getMin().valid);
        REQUIRE(source.getMax().valid);
        std::unique_ptr<RS_Entity> result{source.clone()};
        auto* copy = dynamic_cast<LC_DimArrow*>(result.get());
        REQUIRE(copy);
        CHECK(typeid(*copy) == typeid(source));
        if (const auto* circle = dynamic_cast<const LC_ArrowCircle*>(&source)) {
            const auto* copiedCircle = dynamic_cast<const LC_ArrowCircle*>(copy);
            REQUIRE(copiedCircle);
            CHECK(copiedCircle->getSubType() == circle->getSubType());
        }
        if (const auto* dot = dynamic_cast<const LC_ArrowDot*>(&source)) {
            const auto* copiedDot = dynamic_cast<const LC_ArrowDot*>(copy);
            REQUIRE(copiedDot);
            CHECK(copiedDot->getSubType() == dot->getSubType());
        }
        CHECK(copy->getId() != source.getId());
        CHECK_FALSE(copy->getFlag(RS2::FlagSelected));
        CHECK(source.getFlag(RS2::FlagSelected));
        CHECK(copy->getLayer(false) == &layer);
        CHECK(copy->getPen(false).getLineTypeName() == "ArrowCacheDash");
        CHECK(copy->getPosition().distanceTo(source.getPosition()) < 1e-12);
        CHECK(copy->getDimLinePoint().distanceTo(source.getDimLinePoint()) < 1e-12);
        CHECK(copy->getMin().distanceTo(source.getMin()) < 1e-12);
        CHECK(copy->getMax().distanceTo(source.getMax()) < 1e-12);
        if (i == 7) {
            // The filled closed arrow exports its actual vertices, giving an
            // independent shape check beyond the cached bounding rectangle.
            const auto originalPrimitives = source.exportPrimitives();
            const auto copiedPrimitives = copy->exportPrimitives();
            REQUIRE(originalPrimitives.size() == 1);
            REQUIRE(copiedPrimitives.size() == 1);
            const auto* originalSolid = dynamic_cast<const RS_Solid*>(originalPrimitives.front().get());
            const auto* copiedSolid = dynamic_cast<const RS_Solid*>(copiedPrimitives.front().get());
            REQUIRE(originalSolid);
            REQUIRE(copiedSolid);
            for (int corner = 0; corner < 3; ++corner)
                CHECK(copiedSolid->getCorner(corner).distanceTo(originalSolid->getCorner(corner)) < 1e-12);
        }
        // A subsequent move must preserve the same independently retained shape.
        source.move({-7.0, 5.0});
        copy->move({-7.0, 5.0});
        CHECK(copy->getMin().distanceTo(source.getMin()) < 1e-12);
        CHECK(copy->getMax().distanceTo(source.getMax()) < 1e-12);
    }
}

TEST_CASE("Cloning a dimension retains a transformed cached arrow",
          "[dimension][arrow][clone][cached-display]") {
    RS_DimensionData generic;
    generic.definitionPoint = {0, 4};
    generic.middleOfText = {3, 4};
    generic.text = "retained dimension";
    generic.style = "RetainedStyle";
    generic.m_dimStyleOverride = std::make_unique<LC_DimStyle>();
    generic.m_dimStyleOverride->extensionLine()->setLineTypeFirst("OverrideDash");
    RS_DimAligned source(nullptr, generic, RS_DimAlignedData({0, 0}, {6, 0}));
    auto* arrow = new LC_ArrowHeadClosed(&source, {1, 2}, 0.4, 2.0, M_PI / 12., true);
    RS_Pen pen;
    pen.setLineTypeName("ArrowCacheDash");
    arrow->setPen(pen);
    arrow->scale({0, 0}, {2, 0.5});
    arrow->mirror({0, 0}, {1, 1});
    source.addEntity(arrow);
    const auto originalPrimitives = arrow->exportPrimitives();
    REQUIRE(originalPrimitives.size() == 1);
    std::unique_ptr<RS_Entity> result{source.clone()};
    auto* copy = dynamic_cast<RS_DimAligned*>(result.get());
    REQUIRE(copy);
    CHECK(copy->getText() == "retained dimension");
    CHECK(copy->getStyle() == "RetainedStyle");
    REQUIRE(source.getDimStyleOverride());
    REQUIRE(copy->getDimStyleOverride());
    CHECK(copy->getDimStyleOverride() != source.getDimStyleOverride());
    CHECK(copy->getDimStyleOverride()->extensionLine()->lineTypeFirstRaw() == "OverrideDash");
    REQUIRE(copy->count() == 1);
    auto* copiedArrow = dynamic_cast<LC_ArrowHeadClosed*>(copy->entityAt(0));
    REQUIRE(copiedArrow);
    CHECK(copiedArrow != arrow);
    CHECK(copiedArrow->getParent() == copy);
    CHECK(copiedArrow->getPen(false).getLineTypeName() == "ArrowCacheDash");
    const auto copiedPrimitives = copiedArrow->exportPrimitives();
    REQUIRE(copiedPrimitives.size() == 1);
    const auto* originalSolid = dynamic_cast<const RS_Solid*>(originalPrimitives.front().get());
    const auto* copiedSolid = dynamic_cast<const RS_Solid*>(copiedPrimitives.front().get());
    REQUIRE(originalSolid);
    REQUIRE(copiedSolid);
    for (int corner = 0; corner < 3; ++corner)
        CHECK(copiedSolid->getCorner(corner).distanceTo(originalSolid->getCorner(corner)) < 1e-12);
    const auto before = copiedArrow->getMin();
    arrow->move({7, 8});
    CHECK(copiedArrow->getMin().distanceTo(before) < 1e-12);
}

TEST_CASE("Dimension arrow bounds include the visible stem after transforms",
          "[dimension][arrow][clone][cached-display][stem-bounds]") {
    auto check = [](const LC_DimArrow& arrow, const RS_Vector& stem) {
        CHECK(arrow.getDimLinePoint().distanceTo(stem) < 1e-11);
        CHECK(arrow.getMin().x <= stem.x + 1e-11);
        CHECK(arrow.getMin().y <= stem.y + 1e-11);
        CHECK(arrow.getMax().x >= stem.x - 1e-11);
        CHECK(arrow.getMax().y >= stem.y - 1e-11);
    };
    for (const bool integral : {false, true}) {
        std::unique_ptr<LC_DimArrow> arrow;
        if (integral) arrow = std::make_unique<LC_ArrowIntegral>(nullptr, RS_Vector{10.,3.}, 0., 4.);
        else arrow = std::make_unique<LC_ArrowTick>(nullptr, RS_Vector{10.,3.}, 0., 4., false);
        check(*arrow, {6.,3.});
        arrow->move({2.,-1.});
        check(*arrow, {8.,2.});
        arrow->rotate({0.,0.}, M_PI_2);
        check(*arrow, {-2.,8.});
        arrow->scale({0.,0.}, {-2.,3.});
        check(*arrow, {4.,24.});
        arrow->mirror({0.,0.}, {1.,0.});
        check(*arrow, {4.,-24.});
        const std::unique_ptr<RS_Entity> copy(arrow->clone());
        const auto* copied = dynamic_cast<const LC_DimArrow*>(copy.get());
        REQUIRE(copied);
        check(*copied, {4.,-24.});
    }
}

TEST_CASE("Arrow display transforms keep independently reconstructed geometry",
          "[dimension][arrow][d2]") {
    const RS_Vector origin{3., -2.};
    const double angle = 0.37, size = 2.0, ownAngle = M_PI / 12.;
    const auto place = [&](RS_Vector local) {
        local.move(origin);
        local.rotate(origin, RS_Vector(angle));
        return local;
    };
    const auto checkPoint = [](const LC_DimArrow& arrow, const RS_Vector& expected) {
        CHECK(arrow.getNearestEndpoint(expected, nullptr).distanceTo(expected) < 1e-9);
    };

    LC_ArrowHeadClosed closed(nullptr, origin, angle, size, ownAngle, true);
    const double side = size / std::cos(ownAngle);
    const double halfHeight = std::sin(ownAngle) * side;
    std::vector<RS_Vector> closedVertices{place({-size, -halfHeight}), place({0., 0.}), place({-size, halfHeight})};
    const auto applyAll = [](LC_DimArrow& arrow, std::vector<RS_Vector>& points) {
        arrow.move({4., -7.});
        for (auto& point : points) point.move({4., -7.});
        arrow.rotate({2., -1.}, 0.41);
        for (auto& point : points) point.rotate({2., -1.}, 0.41);
        arrow.scale({-1., 2.}, {-2., 2.});
        for (auto& point : points) point.scale({-1., 2.}, {-2., 2.});
        arrow.mirror({0., 0.}, {1., 1.});
        for (auto& point : points) point.mirror({0., 0.}, {1., 1.});
    };
    applyAll(closed, closedVertices);
    const auto primitives = closed.exportPrimitives();
    REQUIRE(primitives.size() == 1);
    const auto* solid = dynamic_cast<const RS_Solid*>(primitives.front().get());
    REQUIRE(solid);
    for (int i = 0; i < 3; ++i)
        CHECK(solid->getCorner(i).distanceTo(closedVertices[static_cast<std::size_t>(i)]) < 1e-9);
    CHECK(closed.getPosition().distanceTo(closedVertices[1]) < 1e-9);

    std::vector<std::unique_ptr<LC_DimArrow>> arrows;
    arrows.push_back(std::make_unique<LC_ArrowNone>(nullptr, origin, angle, size));
    arrows.push_back(std::make_unique<LC_ArrowTick>(nullptr, origin, angle, size, true));
    arrows.push_back(std::make_unique<LC_ArrowTick>(nullptr, origin, angle, size, false));
    arrows.push_back(std::make_unique<LC_ArrowIntegral>(nullptr, origin, angle, size));
    arrows.push_back(std::make_unique<LC_ArrowHeadOpen>(nullptr, origin, angle, size, ownAngle));
    arrows.push_back(std::make_unique<LC_ArrowBox>(nullptr, origin, angle, size, true));
    arrows.push_back(std::make_unique<LC_ArrowBox>(nullptr, origin, angle, size, false));
    arrows.push_back(std::make_unique<LC_ArrowDatum>(nullptr, origin, angle, size, true));
    arrows.push_back(std::make_unique<LC_ArrowDatum>(nullptr, origin, angle, size, false));
    arrows.push_back(std::make_unique<LC_ArrowHeadClosedBlank>(nullptr, origin, angle, size, ownAngle));
    arrows.push_back(std::make_unique<LC_ArrowHeadClosed>(nullptr, origin, angle, size, ownAngle, false));
    arrows.push_back(std::make_unique<LC_ArrowCircle>(nullptr, origin, angle, size, LC_ArrowCircle::DOT));
    arrows.push_back(std::make_unique<LC_ArrowCircle>(nullptr, origin, angle, size, LC_ArrowCircle::DOT_BLANK));
    arrows.push_back(std::make_unique<LC_ArrowCircle>(nullptr, origin, angle, size, LC_ArrowCircle::ORIGIN_INDICATOR));
    arrows.push_back(std::make_unique<LC_ArrowCircle>(nullptr, origin, angle, size, LC_ArrowCircle::ORIGIN_INDICATOR2));
    arrows.push_back(std::make_unique<LC_ArrowDot>(nullptr, origin, angle, size, LC_ArrowDot::BLANK));
    arrows.push_back(std::make_unique<LC_ArrowDot>(nullptr, origin, angle, size, LC_ArrowDot::SMALL));
    RS_Layer layer("d2-arrow-layer");
    RS_Pen pen;
    pen.setLineTypeName("D2ArrowDash");
    for (std::size_t i = 0; i < arrows.size(); ++i) {
        INFO("arrow=" << i);
        auto& arrow = *arrows[i];
        arrow.setLayer(&layer);
        arrow.setPen(pen);
        std::vector<RS_Vector> expected{arrow.getPosition(), arrow.getDimLinePoint()};
        applyAll(arrow, expected);
        CHECK(arrow.getPosition().distanceTo(expected[0]) < 1e-9);
        CHECK(arrow.getDimLinePoint().distanceTo(expected[1]) < 1e-9);
        checkPoint(arrow, expected[0]);
        CHECK(arrow.getMin().x <= expected[0].x + 1e-9);
        CHECK(arrow.getMin().y <= expected[0].y + 1e-9);
        CHECK(arrow.getMax().x >= expected[0].x - 1e-9);
        CHECK(arrow.getMax().y >= expected[0].y - 1e-9);
        CHECK(arrow.getMin().x <= expected[1].x + 1e-9);
        CHECK(arrow.getMax().x >= expected[1].x - 1e-9);
        std::unique_ptr<RS_Entity> clone{arrow.clone()};
        auto* copied = dynamic_cast<LC_DimArrow*>(clone.get());
        REQUIRE(copied);
        CHECK(typeid(*copied) == typeid(arrow));
        CHECK(copied->getPosition().distanceTo(arrow.getPosition()) < 1e-12);
        CHECK(copied->getDimLinePoint().distanceTo(arrow.getDimLinePoint()) < 1e-12);
        CHECK(copied->getLayer(false) == &layer);
        CHECK(copied->getPen(false).getLineTypeName() == "D2ArrowDash");
        arrows[i].reset();
        CHECK(copied->getPosition().distanceTo(expected[0]) < 1e-9);
        copied->move({-3., 5.});
        CHECK(copied->getPosition().distanceTo(expected[0] + RS_Vector(-3., 5.)) < 1e-9);
        copied->rotate({1., 1.}, -0.22);
        CHECK(copied->getMin().valid);
        CHECK(copied->getMax().valid);
    }
}

TEST_CASE("Circular and dot arrows keep ellipse axes through nonuniform scale",
          "[dimension][arrow][d2][ellipse]") {
    const auto reconstruct = [](RS_Vector axisX, RS_Vector axisY, const RS_Vector& center) {
        axisX.scale({2., 0.5});
        axisY.scale({2., 0.5});
        RS_Vector moved = center;
        moved.scale({0., 0.}, {2., 0.5});
        return std::tuple<RS_Vector, RS_Vector, RS_Vector>{axisX, axisY, moved};
    };
    const auto checkEllipse = [](const LC_ArrowEllipse& ellipse, const RS_Vector& axisX, const RS_Vector& axisY,
                                 const RS_Vector& center, const LC_DimArrow& arrow) {
        CHECK(ellipse.axisX.distanceTo(axisX) < 1e-12);
        CHECK(ellipse.axisY.distanceTo(axisY) < 1e-12);
        CHECK_FALSE(ellipse.isCircle());
        const double extentX = std::hypot(axisX.x, axisY.x);
        const double extentY = std::hypot(axisX.y, axisY.y);
        CHECK(arrow.getMin().x <= center.x - extentX + 1e-12);
        CHECK(arrow.getMax().x >= center.x + extentX - 1e-12);
        CHECK(arrow.getMin().y <= center.y - extentY + 1e-12);
        CHECK(arrow.getMax().y >= center.y + extentY - 1e-12);
        for (int i = 0; i < 8; ++i) {
            const double t = 2. * M_PI * i / 8.;
            const RS_Vector sample = center + axisX * std::cos(t) + axisY * std::sin(t);
            CHECK(arrow.getMin().x <= sample.x + 1e-12);
            CHECK(arrow.getMax().x >= sample.x - 1e-12);
            CHECK(arrow.getMin().y <= sample.y + 1e-12);
            CHECK(arrow.getMax().y >= sample.y - 1e-12);
        }
    };

    for (const auto subtype : {LC_ArrowCircle::DOT, LC_ArrowCircle::DOT_BLANK,
                               LC_ArrowCircle::ORIGIN_INDICATOR, LC_ArrowCircle::ORIGIN_INDICATOR2}) {
        INFO("circle=" << subtype);
        LC_ArrowCircle circle(nullptr, {3., 4.}, 0.0, 2., subtype);
        const auto [axisX, axisY, center] = reconstruct({1., 0.}, {0., 1.}, circle.getPosition());
        circle.scale({0., 0.}, {2., 0.5});
        CHECK(circle.getPosition() == center);
        checkEllipse(circle.getEllipse(), axisX, axisY, center, circle);
        if (subtype == LC_ArrowCircle::ORIGIN_INDICATOR2) {
            CHECK(circle.getInnerEllipse().axisX.distanceTo(axisX * 0.5) < 1e-12);
            CHECK(circle.getInnerEllipse().axisY.distanceTo(axisY * 0.5) < 1e-12);
        }
        std::unique_ptr<RS_Entity> clone{circle.clone()};
        auto* copied = dynamic_cast<LC_ArrowCircle*>(clone.get());
        REQUIRE(copied);
        CHECK(copied->getEllipse().axisX == circle.getEllipse().axisX);
        CHECK(copied->getEllipse().axisY == circle.getEllipse().axisY);
        circle.rotate(center, M_PI_2);
        RS_Vector rotatedX = axisX, rotatedY = axisY;
        rotatedX.rotate(M_PI_2);
        rotatedY.rotate(M_PI_2);
        CHECK(circle.getEllipse().axisX.distanceTo(rotatedX) < 1e-12);
        CHECK(circle.getEllipse().axisY.distanceTo(rotatedY) < 1e-12);
        copied->mirror({0., 0.}, {1., 0.});
        CHECK(copied->getEllipse().axisX.distanceTo(RS_Vector(axisX.x, -axisX.y)) < 1e-12);
        CHECK(copied->getEllipse().axisY.distanceTo(RS_Vector(axisY.x, -axisY.y)) < 1e-12);
    }

    for (const auto subtype : {LC_ArrowDot::BLANK, LC_ArrowDot::SMALL}) {
        INFO("dot=" << subtype);
        auto dot = std::make_unique<LC_ArrowDot>(nullptr, RS_Vector{3., 4.}, 0.0, 2., subtype);
        const double radius = subtype == LC_ArrowDot::BLANK ? 0.5 : 0.2;
        const auto [axisX, axisY, center] = reconstruct({radius, 0.}, {0., radius}, dot->getPosition());
        dot->scale({0., 0.}, {2., 0.5});
        CHECK(dot->getPosition() == center);
        checkEllipse(dot->getEllipse(), axisX, axisY, center, *dot);
        std::unique_ptr<RS_Entity> clone{dot->clone()};
        auto* copied = dynamic_cast<LC_ArrowDot*>(clone.get());
        REQUIRE(copied);
        CHECK(copied->getEllipse().axisX == dot->getEllipse().axisX);
        dot.reset();
        CHECK(copied->getPosition() == center);
        copied->scale({0., 0.}, {-1., -1.});
        CHECK_FALSE(copied->getEllipse().isCircle());
        CHECK(copied->getEllipse().axisX.distanceTo(-axisX) < 1e-12);
        CHECK(copied->getEllipse().axisY.distanceTo(-axisY) < 1e-12);
        CHECK(copied->getArrowSize() == Catch::Approx(2.));
    }

    LC_ArrowCircle reflected(nullptr, {3., 4.}, 0.0, 2., LC_ArrowCircle::DOT_BLANK);
    reflected.scale({0., 0.}, {-2., 2.});
    CHECK(reflected.getArrowSize() == Catch::Approx(4.));
    CHECK(reflected.getEllipse().isCircle());
    CHECK(reflected.getEllipse().axisX.magnitude() == Catch::Approx(2.));
}

TEST_CASE("Arrow transforms refuse nonfinite input without changing the source",
          "[dimension][arrow][d2][refusal]") {
    LC_ArrowHeadClosed closed(nullptr, {1., 2.}, 0.4, 2., M_PI / 12., true);
    const auto position = closed.getPosition();
    const auto dimLine = closed.getDimLinePoint();
    const auto low = closed.getMin(), high = closed.getMax();
    CHECK_FALSE(closed.tryMove({std::numeric_limits<double>::quiet_NaN(), 0.}));
    CHECK_FALSE(closed.tryScale({0., 0.}, {std::numeric_limits<double>::infinity(), 1.}));
    CHECK_FALSE(closed.tryRotate({0., 0.}, std::numeric_limits<double>::quiet_NaN()));
    CHECK_FALSE(closed.tryMirror({0., 0.}, {0., 0.}));
    closed.move({std::numeric_limits<double>::infinity(), 1.});
    closed.scale({0., 0.}, {1., std::numeric_limits<double>::quiet_NaN()});
    CHECK(closed.getPosition() == position);
    CHECK(closed.getDimLinePoint() == dimLine);
    CHECK(closed.getMin() == low);
    CHECK(closed.getMax() == high);

    LC_ArrowCircle circle(nullptr, {3., 4.}, 0.0, 2., LC_ArrowCircle::DOT_BLANK);
    const auto circlePos = circle.getPosition();
    auto staged = LC_OffsetCurveTransform::prepare(
        circle, {LC_OffsetCurveTransform::Step::move({std::numeric_limits<double>::quiet_NaN(), 0.})});
    CHECK_FALSE(staged);
    CHECK(circle.getPosition() == circlePos);
    auto scaled = LC_OffsetCurveTransform::prepare(
        circle, {LC_OffsetCurveTransform::Step::scale({0., 0.}, {2., 0.5})});
    REQUIRE(scaled);
    auto* scaledCircle = dynamic_cast<LC_ArrowCircle*>(scaled.entity.get());
    REQUIRE(scaledCircle);
    CHECK(scaledCircle->getEllipse().axisX == RS_Vector(2., 0.));
    CHECK(scaledCircle->getEllipse().axisY == RS_Vector(0., 0.5));
    CHECK(circle.getEllipse().isCircle());
}
