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
****************************************************************************/

// A closed polyline draws its closing edge as a segment of its own, made every
// time the polyline is ended (each vertex the importers add ends it again) and
// added to the polyline. When the last vertex is the start, the edge has no
// length and is not added, and nothing freed it: every such polyline, as
// 3DFACE and POLYLINE import make them, leaked one line.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <fstream>
#include <limits>
#include <optional>
#include <string>

#include "lc_filtertestsupport.h"
#include "lc_heapprobe.h"
#include "rs_graphic.h"
#include "rs_line.h"
#include "rs_polyline.h"

namespace {

RS_Polyline makeClosed(const std::initializer_list<RS_Vector> vertices) {
    RS_Polyline polyline(nullptr, RS_PolylineData(RS_Vector(false), RS_Vector(false), true));
    for (const RS_Vector& v : vertices) {
        polyline.addVertex(v, 0.0);
    }
    return polyline;
}

// a square, with its first vertex given again as the last
RS_Polyline squareWithStartRepeated() {
    return makeClosed({RS_Vector(0.0, 0.0), RS_Vector(10.0, 0.0), RS_Vector(10.0, 10.0), RS_Vector(0.0, 10.0),
                       RS_Vector(0.0, 0.0)});
}

} // namespace

TEST_CASE("A closed polyline ending on its start has no closing edge of no length", "[polyline][closing]") {
    const RS_Polyline polyline = squareWithStartRepeated();
    CHECK(polyline.isClosed());
    // the four sides; the fifth vertex is where the first began
    CHECK(polyline.count() == 4);
    for (const RS_Entity* side : polyline) {
        CHECK(side->getLength() > 1.0E-4);
    }
}

TEST_CASE("A closed polyline gets one closing edge, however often it is ended", "[polyline][closing]") {
    RS_Polyline triangle = makeClosed({RS_Vector(0.0, 0.0), RS_Vector(10.0, 0.0), RS_Vector(10.0, 10.0)});
    REQUIRE(triangle.count() == 3);
    const RS_Vector start = triangle.getStartpoint();

    for (int i = 0; i < 3; ++i) {
        triangle.endPolyline();
        REQUIRE(triangle.count() == 3);
    }
    const RS_Entity* closing = triangle.last();
    REQUIRE(closing != nullptr);
    CHECK(closing->getEndpoint().distanceTo(start) < 1.0E-9);

    // a copy closes itself too
    const RS_Polyline copy(triangle);
    CHECK(copy.count() == 3);
}

TEST_CASE("Reversing a polyline keeps stored endpoints aligned with its segments",
          "[polyline][direction]") {
    RS_Polyline open;
    open.addVertex({0.0, 0.0});
    open.addVertex({10.0, 0.0}, 0.25);
    open.addVertex({10.0, 10.0});

    RS_Polyline closed = makeClosed({RS_Vector(0.0, 0.0), RS_Vector(10.0, 0.0),
                                     RS_Vector(10.0, 10.0)});
    for (RS_Polyline* polyline : {&open, &closed}) {
        polyline->revertDirection();
        const RS_Entity* first = polyline->first();
        const RS_Entity* last = polyline->last();
        REQUIRE(first != nullptr);
        REQUIRE(last != nullptr);
        CHECK(polyline->getStartpoint().distanceTo(first->getStartpoint()) < 1.0e-9);
        const RS_Entity* endpointSegment = polyline->isClosed()
            ? polyline->entityAt(polyline->count() - 2)
            : last;
        REQUIRE(endpointSegment != nullptr);
        CHECK(polyline->getEndpoint().distanceTo(endpointSegment->getEndpoint()) < 1.0e-9);
    }
}

// Once the polyline has been built and dropped, everything it allocated is
// freed: the heap must not grow.
TEST_CASE("Building a closed polyline that ends on its start leaves nothing behind", "[polyline][closing][leak]") {
    squareWithStartRepeated(); // warm up

    const std::optional<std::size_t> before = lc::test::heapBytesInUse();
    for (int i = 0; i < 200; ++i) {
        squareWithStartRepeated();
    }
    const std::optional<std::size_t> after = lc::test::heapBytesInUse();

    if (before.has_value() && after.has_value()) {
        CHECK(*after <= *before);
    }
}

namespace {

constexpr double kAuthoredTiny = 5.0e-5;

RS_Polyline tinyClosed() {
    return makeClosed({RS_Vector(0.0, 0.0), RS_Vector(1.0, 0.0), RS_Vector(1.0, 1.0),
                       RS_Vector(kAuthoredTiny, 0.0)});
}

RS_Polyline roundoffClosed() {
    const RS_Vector start(1.0, 2.0);
    const RS_Vector almost(std::nextafter(start.x, start.x + 1.0), start.y);
    return makeClosed({start, RS_Vector(2.0, 2.0), RS_Vector(2.0, 3.0), almost});
}

void writeText(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path);
    REQUIRE(out);
    out << text;
}

std::string lwTinyClosedDxf() {
    return "0\nSECTION\n2\nENTITIES\n0\nLWPOLYLINE\n8\n0\n90\n4\n70\n1\n"
           "10\n0\n20\n0\n10\n1\n20\n0\n10\n1\n20\n1\n10\n5e-5\n20\n0\n"
           "0\nENDSEC\n0\nEOF\n";
}

std::string legacyTinyClosedDxf() {
    return "0\nSECTION\n2\nENTITIES\n0\nPOLYLINE\n8\n0\n66\n1\n70\n1\n"
           "0\nVERTEX\n8\n0\n10\n0\n20\n0\n30\n0\n"
           "0\nVERTEX\n8\n0\n10\n1\n20\n0\n30\n0\n"
           "0\nVERTEX\n8\n0\n10\n1\n20\n1\n30\n0\n"
           "0\nVERTEX\n8\n0\n10\n5e-5\n20\n0\n30\n0\n"
           "0\nSEQEND\n8\n0\n0\nENDSEC\n0\nEOF\n";
}

RS_Polyline* onlyPolyline(RS_Graphic& graphic) {
    RS_Polyline* found = nullptr;
    for (RS_Entity* entity : graphic) {
        auto* polyline = dynamic_cast<RS_Polyline*>(entity);
        if (polyline == nullptr) {
            continue;
        }
        REQUIRE(found == nullptr);
        found = polyline;
    }
    REQUIRE(found != nullptr);
    return found;
}

void checkTinyClosed(const RS_Polyline& polyline) {
    CHECK(polyline.isClosed());
    REQUIRE(polyline.count() == 4);
    const RS_Entity* closing = polyline.last();
    REQUIRE(closing != nullptr);
    CHECK(closing->getLength() == Catch::Approx(kAuthoredTiny).margin(1e-12));
    CHECK(closing->getEndpoint().distanceTo(polyline.getStartpoint()) < 1e-12);
}

} // namespace

TEST_CASE("A closed polyline keeps a deliberately authored tiny closing edge",
          "[polyline][closing][tiny-closed]") {
    const RS_Polyline polyline = tinyClosed();
    checkTinyClosed(polyline);

    const RS_Polyline copy(polyline);
    checkTinyClosed(copy);

    RS_Polyline edited = tinyClosed();
    edited.moveRef(RS_Vector(1.0, 1.0), RS_Vector(0.0, 0.25));
    CHECK(edited.isClosed());
    REQUIRE(edited.count() == 4);
    CHECK(edited.last()->getLength() == Catch::Approx(kAuthoredTiny).margin(1e-12));

    RS_Polyline movedEnd = tinyClosed();
    movedEnd.moveRef(RS_Vector(kAuthoredTiny, 0.0), RS_Vector(0.0, 1.0e-5));
    CHECK(movedEnd.isClosed());
    REQUIRE(movedEnd.count() == 4);
    CHECK(movedEnd.getStartpoint().distanceTo(RS_Vector(0.0, 0.0)) < 1e-12);
    CHECK(movedEnd.last()->getStartpoint().distanceTo(RS_Vector(kAuthoredTiny, 1.0e-5)) < 1e-12);
    CHECK(movedEnd.last()->getEndpoint().distanceTo(RS_Vector(0.0, 0.0)) < 1e-12);

    RS_Polyline scaled = tinyClosed();
    scaled.scale(RS_Vector(0.0, 0.0), RS_Vector(2.0, 0.5));
    CHECK(scaled.isClosed());
    REQUIRE(scaled.count() == 4);
    CHECK(scaled.last()->getLength() == Catch::Approx(kAuthoredTiny * 2.0).margin(1e-12));
}

TEST_CASE("A closed polyline keeps authored closing edges at or below RS_TOLERANCE",
          "[polyline][closing][tiny-closed]") {
    for (const double gap : {1.0e-11, 5.0e-11, 1.0e-10}) {
        CAPTURE(gap);
        const RS_Polyline polyline = makeClosed({RS_Vector(0.0, 0.0), RS_Vector(1.0, 0.0),
                                                 RS_Vector(1.0, 1.0), RS_Vector(gap, 0.0)});
        CHECK(polyline.isClosed());
        REQUIRE(polyline.count() == 4);
        const RS_Entity* closing = polyline.last();
        REQUIRE(closing != nullptr);
        CHECK(closing->getLength() == Catch::Approx(gap).epsilon(1.0e-9));
        CHECK(closing->getEndpoint().distanceTo(polyline.getStartpoint()) < 1e-15);
    }
}

TEST_CASE("A closed polyline does not keep a roundoff closing gap",
          "[polyline][closing][tiny-closed]") {
    const RS_Polyline polyline = roundoffClosed();
    CHECK(polyline.isClosed());
    CHECK(polyline.count() == 3);
    for (const RS_Entity* side : polyline) {
        CHECK(side->getLength() > RS_TOLERANCE);
    }
}

TEST_CASE("Tiny closed polyline edges survive LWPOLYLINE and legacy POLYLINE import",
          "[polyline][closing][tiny-closed][dxf]") {
    REQUIRE(lc::test::ensureSettings());
    const lc::test::OutputDirectory out("tiny_closed_polyline_import");

    const auto lwPath = out.file("tiny_lw.dxf");
    writeText(lwPath, lwTinyClosedDxf());
    RS_Graphic lwGraphic;
    lwGraphic.initForNewDocument();
    REQUIRE(lc::test::importDrawing(lwGraphic, lwPath, RS2::FormatDXFRW));
    checkTinyClosed(*onlyPolyline(lwGraphic));

    const auto legacyPath = out.file("tiny_legacy.dxf");
    writeText(legacyPath, legacyTinyClosedDxf());
    RS_Graphic legacyGraphic;
    legacyGraphic.initForNewDocument();
    REQUIRE(lc::test::importDrawing(legacyGraphic, legacyPath, RS2::FormatDXFRW));
    checkTinyClosed(*onlyPolyline(legacyGraphic));
}

TEST_CASE("A tiny closed polyline survives DXF export and reopen",
          "[polyline][closing][tiny-closed][dxf]") {
    REQUIRE(lc::test::ensureSettings());
    RS_Graphic graphic;
    graphic.initForNewDocument();
    graphic.addEntity(tinyClosed().clone());

    const lc::test::OutputDirectory out("tiny_closed_polyline_reopen");
    const auto path = out.file("tiny_closed.dxf");
    REQUIRE(lc::test::exportDrawing(graphic, path, RS2::FormatDXFRW2018));

    RS_Graphic reopened;
    reopened.initForNewDocument();
    REQUIRE(lc::test::importDrawing(reopened, path, RS2::FormatDXFRW2018));
    checkTinyClosed(*onlyPolyline(reopened));
}
