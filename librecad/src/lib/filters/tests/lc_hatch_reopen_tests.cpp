/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// H3: DXF/DWG hatch export keeps authored mixed edges, holes and splines so
// reopen joins within the existing 8-ulp rule. A lost hatch still fails
// file status.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <QString>

#include "drw_entities.h"
#include "lc_containertraverser.h"
#include "lc_drwnullinterface.h"
#include "lc_filtertestsupport.h"
#include "lc_splinepoints.h"
#include "libdwgr.h"
#include "rs_ellipse.h"
#include "rs_filterdxfrw.h"
#include "rs_graphic.h"
#include "rs_hatch.h"
#include "rs_line.h"
#include "rs_spline.h"

namespace {

constexpr double kPi = 3.141592653589793;

RS_Hatch* firstHatch(RS_EntityContainer& container) {
    for (RS_Entity* entity : container) {
        if (entity != nullptr && entity->rtti() == RS2::EntityHatch)
            return static_cast<RS_Hatch*>(entity);
    }
    return nullptr;
}

int countType(const RS_EntityContainer& container, RS2::EntityType type) {
    int count = 0;
    for (RS_Entity* entity : container) {
        if (entity != nullptr && entity->rtti() == type) ++count;
    }
    return count;
}

std::vector<RS_EntityContainer*> sourceLoops(RS_Hatch& hatch) {
    std::vector<RS_EntityContainer*> loops;
    for (RS_Entity* entity : hatch) {
        if (entity != nullptr && entity->isContainer() &&
            !entity->getFlag(RS2::FlagHatchChild))
            loops.push_back(static_cast<RS_EntityContainer*>(entity));
    }
    return loops;
}

int countAtomic(const RS_EntityContainer& container, RS2::EntityType type) {
    int count = 0;
    lc::LC_ContainerTraverser traverser{container, RS2::ResolveNone};
    for (const RS_Entity* entity : traverser.entities()) {
        if (entity != nullptr && entity->rtti() == type) ++count;
    }
    return count;
}

int countHatchEdges(RS_Hatch& hatch, RS2::EntityType type) {
    int count = 0;
    for (RS_EntityContainer* loop : sourceLoops(hatch))
        count += countAtomic(*loop, type);
    return count;
}

RS_Spline* firstSpline(RS_Hatch& hatch) {
    for (RS_EntityContainer* loop : sourceLoops(hatch)) {
        for (RS_Entity* edge : *loop) {
            if (auto* spline = dynamic_cast<RS_Spline*>(edge))
                return spline;
        }
    }
    return nullptr;
}

std::vector<RS_Spline*> hatchSplines(RS_Hatch& hatch) {
    std::vector<RS_Spline*> splines;
    for (RS_EntityContainer* loop : sourceLoops(hatch)) {
        for (RS_Entity* edge : *loop) {
            if (auto* spline = dynamic_cast<RS_Spline*>(edge))
                splines.push_back(spline);
        }
    }
    return splines;
}

RS_Spline* splineOfDegree(RS_Hatch& hatch, int degree) {
    for (RS_Spline* spline : hatchSplines(hatch)) {
        if (spline->getDegree() == degree)
            return spline;
    }
    return nullptr;
}

bool splineClosed(RS_Hatch& hatch) {
    if (RS_Spline* spline = firstSpline(hatch))
        return spline->isClosed();
    return false;
}

std::vector<RS_Vector> splineStroke(RS_Hatch& hatch) {
    std::vector<RS_Vector> points;
    if (RS_Spline* spline = firstSpline(hatch))
        spline->fillStrokePoints(64, points);
    REQUIRE(points.size() > 8);
    return points;
}

std::vector<RS_Vector> splineStrokeOf(RS_Spline& spline) {
    std::vector<RS_Vector> points;
    spline.fillStrokePoints(64, points);
    REQUIRE(points.size() > 8);
    return points;
}

double nearestStrokeDistanceOf(RS_Spline& spline, const RS_Vector& point) {
    double best = RS_MAXDOUBLE;
    for (const RS_Vector& sample : splineStrokeOf(spline))
        best = std::min(best, sample.distanceTo(point));
    return best;
}

void requireSplineSource(const RS_Spline& actual, const RS_Spline& expected) {
    CHECK(actual.getDegree() == expected.getDegree());
    CHECK(actual.isClosed() == expected.isClosed());
    const bool closedOrPeriodic =
        actual.getData().m_closedFlag || actual.getData().m_periodicFlag;
    CHECK(closedOrPeriodic == expected.isClosed());
    REQUIRE(actual.getData().knotslist.size() == expected.getData().knotslist.size());
    for (std::size_t i = 0; i < expected.getData().knotslist.size(); ++i)
        CHECK(actual.getData().knotslist[i] ==
              Catch::Approx(expected.getData().knotslist[i]).margin(1e-9));
    REQUIRE(actual.getData().weights.size() == expected.getData().weights.size());
    for (std::size_t i = 0; i < expected.getData().weights.size(); ++i)
        CHECK(actual.getData().weights[i] ==
              Catch::Approx(expected.getData().weights[i]).margin(1e-9));
    REQUIRE(actual.getData().controlPoints.size() ==
            expected.getData().controlPoints.size());
    REQUIRE_FALSE(actual.getData().controlPoints.empty());
    CHECK(actual.getData().controlPoints.front().x ==
          Catch::Approx(expected.getData().controlPoints.front().x).margin(1e-9));
    CHECK(actual.getData().controlPoints.front().y ==
          Catch::Approx(expected.getData().controlPoints.front().y).margin(1e-9));
    CHECK(actual.getData().controlPoints.back().x ==
          Catch::Approx(expected.getData().controlPoints.back().x).margin(1e-9));
    CHECK(actual.getData().controlPoints.back().y ==
          Catch::Approx(expected.getData().controlPoints.back().y).margin(1e-9));
    CHECK(actual.getStartpoint().x ==
          Catch::Approx(expected.getStartpoint().x).margin(1e-9));
    CHECK(actual.getStartpoint().y ==
          Catch::Approx(expected.getStartpoint().y).margin(1e-9));
    CHECK(actual.getEndpoint().x ==
          Catch::Approx(expected.getEndpoint().x).margin(1e-9));
    CHECK(actual.getEndpoint().y ==
          Catch::Approx(expected.getEndpoint().y).margin(1e-9));
}

RS_Vector splineSample(RS_Hatch& hatch, double fraction) {
    const auto points = splineStroke(hatch);
    const auto index = static_cast<std::size_t>(
        fraction * static_cast<double>(points.size() - 1));
    return points[index];
}

double nearestStrokeDistance(RS_Hatch& hatch, const RS_Vector& point) {
    double best = RS_MAXDOUBLE;
    for (const RS_Vector& sample : splineStroke(hatch))
        best = std::min(best, sample.distanceTo(point));
    return best;
}

RS_Spline* closedBoxSpline(RS_EntityContainer* parent, int degree,
                           const std::vector<double>& weights,
                           const std::vector<RS_Vector>& corners) {
    auto* spline = new RS_Spline(parent, RS_SplineData(degree, false));
    for (std::size_t i = 0; i < corners.size(); ++i)
        spline->addControlPoint(corners[i], weights.empty() ? 1.0 : weights[i]);
    spline->setClosed(true);
    spline->update();
    return spline;
}

void addRect(RS_EntityContainer& loop, const RS_Vector& a, const RS_Vector& b,
             const RS_Vector& c, const RS_Vector& d) {
    loop.addEntity(new RS_Line(&loop, a, b));
    loop.addEntity(new RS_Line(&loop, b, c));
    loop.addEntity(new RS_Line(&loop, c, d));
    loop.addEntity(new RS_Line(&loop, d, a));
}

void addIslandBoundary(RS_Hatch& hatch,
                       double ox1, double oy1, double ox2, double oy2,
                       double ix1, double iy1, double ix2, double iy2) {
    auto* loop = new RS_EntityContainer(&hatch);
    addRect(*loop, {ox1, oy1}, {ox2, oy1}, {ox2, oy2}, {ox1, oy2});
    addRect(*loop, {ix1, iy1}, {ix2, iy1}, {ix2, iy2}, {ix1, iy2});
    hatch.addEntity(loop);
}

std::unique_ptr<RS_Graphic> solidGraphic() {
    auto graphic = std::make_unique<RS_Graphic>();
    graphic->initForNewDocument();
    return graphic;
}

RS_Hatch* addSolidHatch(RS_Graphic& graphic) {
    auto* hatch = new RS_Hatch(&graphic, RS_HatchData(true, 1.0, 0.0, QStringLiteral("SOLID")));
    graphic.addEntity(hatch);
    return hatch;
}

void writeFile(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path);
    REQUIRE(out);
    out << text;
    REQUIRE(out.good());
}

std::string dxfDocument(const std::string& entities) {
    return
        "0\nSECTION\n2\nHEADER\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n0\nTABLE\n2\nLAYER\n70\n1\n"
        "0\nLAYER\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n" + entities + "0\nENDSEC\n0\nEOF\n";
}

std::string fitPointSplineLineHatchDxf() {
    return dxfDocument(
        "0\nHATCH\n8\n0\n100\nAcDbEntity\n100\nAcDbHatch\n"
        "10\n0\n20\n0\n30\n0\n210\n0\n220\n0\n230\n1\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n1\n92\n1\n93\n2\n"
        "72\n4\n94\n2\n73\n0\n74\n0\n95\n0\n96\n0\n97\n5\n"
        "11\n-1\n21\n0\n11\n-0.5\n21\n0.75\n11\n0\n21\n1\n"
        "11\n0.5\n21\n0.75\n11\n1\n21\n0\n"
        "72\n1\n10\n1\n20\n0\n11\n-1\n21\n0\n97\n0\n"
        "75\n0\n76\n1\n98\n0\n");
}

std::string controlNetSplineLineHatchDxf() {
    return dxfDocument(
        "0\nHATCH\n8\n0\n100\nAcDbEntity\n100\nAcDbHatch\n"
        "10\n0\n20\n0\n30\n0\n210\n0\n220\n0\n230\n1\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n1\n92\n1\n93\n2\n"
        "72\n4\n94\n2\n73\n0\n74\n0\n95\n6\n96\n3\n"
        "40\n0\n40\n0\n40\n0\n40\n1\n40\n1\n40\n1\n"
        "10\n-1\n20\n0\n10\n0\n20\n0.5\n10\n1\n20\n0\n97\n0\n"
        "72\n1\n10\n1\n20\n0\n11\n-1\n21\n0\n97\n0\n"
        "75\n0\n76\n1\n98\n0\n");
}

LC_SplinePoints* firstSplinePoints(RS_Hatch& hatch) {
    for (RS_EntityContainer* loop : sourceLoops(hatch)) {
        for (RS_Entity* edge : *loop) {
            if (auto* spline = dynamic_cast<LC_SplinePoints*>(edge))
                return spline;
        }
    }
    return nullptr;
}

std::string ellipseSectorHatchDxf(double angle1, double angle2, bool ccw) {
    const auto pointAt = [&](double degrees) {
        const double angle = (ccw ? degrees : -degrees) * kPi / 180.0;
        const double radius =
            20.0 / std::hypot(0.5 * std::cos(angle), std::sin(angle));
        return RS_Vector{50.0 + radius * std::cos(angle),
                         30.0 + radius * std::sin(angle)};
    };
    const RS_Vector start = pointAt(angle1);
    const RS_Vector end = pointAt(angle2);
    std::ostringstream out;
    out.precision(17);
    out << "0\nSECTION\n2\nENTITIES\n"
           "0\nHATCH\n5\n30\n100\nAcDbEntity\n8\n0\n100\nAcDbHatch\n"
           "10\n0.0\n20\n0.0\n30\n0.0\n210\n0.0\n220\n0.0\n230\n1\n"
           "2\nSOLID\n70\n1\n71\n0\n91\n1\n92\n1\n93\n3\n"
           "72\n3\n10\n50.0\n20\n30.0\n11\n40.0\n21\n0.0\n40\n0.5\n"
           "50\n" << angle1 << "\n51\n" << angle2 << "\n73\n" << ccw << "\n"
           "72\n1\n10\n" << end.x << "\n20\n" << end.y
        << "\n11\n50.0\n21\n30.0\n"
           "72\n1\n10\n50.0\n20\n30.0\n11\n" << start.x << "\n21\n" << start.y
        << "\n97\n0\n75\n0\n76\n1\n98\n0\n"
           "0\nENDSEC\n0\nEOF\n";
    return out.str();
}

double sectorArea(double angle1, double angle2) {
    const auto parameter = [](double degrees) {
        const double angle = degrees * kPi / 180.0;
        return std::atan2(std::sin(angle), 0.5 * std::cos(angle));
    };
    double sweep = parameter(angle2) - parameter(angle1);
    while (sweep <= 0.0) sweep += 2 * kPi;
    return 0.5 * 40.0 * 20.0 * sweep;
}

void writeText(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path);
    REQUIRE(out);
    out << text;
    REQUIRE(out.good());
}

#ifdef DWGSUPPORT
class HatchCapture : public lc::test::NullDrwInterface {
public:
    int hatchCount{0};
    DRW_Hatch hatch;
    void addHatch(const DRW_Hatch* data) override {
        if (data != nullptr && hatchCount == 0) {
            hatch = *data;
            ++hatchCount;
        }
    }
};
#endif

void requireReopenedHatch(RS_Graphic& graphic) {
    RS_Hatch* hatch = firstHatch(graphic);
    REQUIRE(hatch);
    CHECK(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
}

} // namespace

TEST_CASE("exportLoops clones mixed source edges without reversing them",
          "[hatch][h3][export]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h3_export_mixed");
    const auto source = out.file("source.dxf");
    writeText(source, ellipseSectorHatchDxf(20.0, 130.0, false));

    RS_Graphic graphic;
    REQUIRE(lc::test::importDrawing(graphic, source, RS2::FormatDXFRW));
    RS_Hatch* hatch = firstHatch(graphic);
    REQUIRE(hatch);
    auto loops = sourceLoops(*hatch);
    REQUIRE(loops.size() == 1);
    REQUIRE(loops.front()->count() == 3);

    RS_Entity* sourceEllipse = nullptr;
    RS_Line* sourceLine = nullptr;
    for (RS_Entity* edge : *loops.front()) {
        if (edge && edge->rtti() == RS2::EntityEllipse)
            sourceEllipse = edge;
        if (edge && edge->rtti() == RS2::EntityLine && sourceLine == nullptr)
            sourceLine = static_cast<RS_Line*>(edge);
    }
    REQUIRE(sourceEllipse);
    REQUIRE(sourceLine);

    const auto exported = hatch->exportLoops();
    REQUIRE(exported.size() == 1);
    REQUIRE(exported.front().edges);
    CHECK(countAtomic(*exported.front().edges, RS2::EntityEllipse) == 1);
    CHECK(countAtomic(*exported.front().edges, RS2::EntityLine) == 2);

    RS_Entity* exportedEllipse = nullptr;
    RS_Line* exportedLine = nullptr;
    for (RS_Entity* edge : *exported.front().edges) {
        if (edge && edge->rtti() == RS2::EntityEllipse)
            exportedEllipse = edge;
        if (edge && edge->rtti() == RS2::EntityLine && exportedLine == nullptr)
            exportedLine = static_cast<RS_Line*>(edge);
    }
    REQUIRE(exportedEllipse);
    REQUIRE(exportedLine);
    CHECK(exportedEllipse->getStartpoint().x == sourceEllipse->getStartpoint().x);
    CHECK(exportedEllipse->getStartpoint().y == sourceEllipse->getStartpoint().y);
    CHECK(exportedEllipse->getEndpoint().x == sourceEllipse->getEndpoint().x);
    CHECK(exportedEllipse->getEndpoint().y == sourceEllipse->getEndpoint().y);
    CHECK(exportedLine->getStartpoint().x == sourceLine->getStartpoint().x);
    CHECK(exportedLine->getStartpoint().y == sourceLine->getStartpoint().y);
}

TEST_CASE("Mixed elliptic sector hatches reopen from DXF",
          "[hatch][h3][dxf][ellipse]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h3_sector_dxf");
    const double angle1 = GENERATE(20.0, 200.0, 300.0, 250.0, -60.0);
    const bool ccw = GENERATE(true, false);
    const double angle2 = angle1 == 20.0 ? 130.0
                        : angle1 == 200.0 ? 340.0
                        : angle1 == 300.0 ? 400.0
                        : angle1 == 250.0 ? 560.0
                        : 40.0;
    CAPTURE(angle1, angle2, ccw);

    const auto source = out.file("source.dxf");
    const auto saved = out.file("saved.dxf");
    writeText(source, ellipseSectorHatchDxf(angle1, angle2, ccw));

    RS_Graphic graphic;
    REQUIRE(lc::test::importDrawing(graphic, source, RS2::FormatDXFRW));
    RS_Hatch* hatch = firstHatch(graphic);
    REQUIRE(hatch);
    CHECK(hatch->getTotalArea() == Catch::Approx(sectorArea(angle1, angle2)).epsilon(1e-3));
    REQUIRE(lc::test::exportDrawing(graphic, saved, RS2::FormatDXFRW2013));

    const auto records = lc::test::dxfRecords(saved, "HATCH");
    REQUIRE(records.size() == 1);
    CHECK(records.front().own(72).size() == 3);
    CHECK(records.front().own(50).size() == 1);
    CHECK(records.front().own(51).size() == 1);

    RS_Graphic reopened;
    REQUIRE(lc::test::importDrawing(reopened, saved, RS2::FormatDXFRW));
    requireReopenedHatch(reopened);
    RS_Hatch* read = firstHatch(reopened);
    CHECK(read->getTotalArea() == Catch::Approx(sectorArea(angle1, angle2)).epsilon(1e-3));
    CHECK(countHatchEdges(*read, RS2::EntityEllipse) == 1);
    CHECK(countHatchEdges(*read, RS2::EntityLine) == 2);
}

TEST_CASE("A mixed spline and line hatch keeps knots weights and locus on DXF reopen",
          "[hatch][h3][dxf][spline]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = solidGraphic();
    RS_Hatch* hatch = addSolidHatch(*graphic);
    auto* loop = new RS_EntityContainer(hatch);
    RS_SplineData data(2, false);
    data.controlPoints = {{0.0, 0.0}, {2.0, 4.0}, {4.0, 0.0}};
    data.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    data.weights = {1.0, 2.5, 1.0};
    loop->addEntity(new RS_Spline(loop, data));
    loop->addEntity(new RS_Line(loop, {4.0, 0.0}, {0.0, 0.0}));
    hatch->addEntity(loop);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    RS_Spline* source = firstSpline(*hatch);
    REQUIRE(source);
    const auto knots = source->getData().knotslist;
    const auto weights = source->getData().weights;
    const RS_Vector locus = splineSample(*hatch, 0.5);

    const auto exported = hatch->exportLoops();
    REQUIRE(exported.size() == 1);
    CHECK(countAtomic(*exported.front().edges, RS2::EntitySpline) == 1);
    CHECK(countAtomic(*exported.front().edges, RS2::EntityLine) == 1);

    lc::test::OutputDirectory out("h3_spline_line_dxf");
    const auto file = out.file("spline_line.dxf");
    REQUIRE(lc::test::exportDrawing(*graphic, file, RS2::FormatDXFRW2013));
    const auto records = lc::test::dxfRecords(file, "HATCH");
    REQUIRE(records.size() == 1);
    CHECK(records.front().own(72) == std::vector<std::string>{"4", "1"});
    REQUIRE(records.front().own(40).size() == knots.size());
    for (std::size_t i = 0; i < knots.size(); ++i)
        CHECK(std::stod(records.front().own(40)[i]) == Catch::Approx(knots[i]));
    REQUIRE(records.front().own(42).size() == weights.size());
    for (std::size_t i = 0; i < weights.size(); ++i)
        CHECK(std::stod(records.front().own(42)[i]) == Catch::Approx(weights[i]));
    REQUIRE(records.front().own(74).size() == 1);
    CHECK(records.front().own(74).front() == "0");

    RS_Graphic reopened;
    REQUIRE(lc::test::importDrawing(reopened, file, RS2::FormatDXFRW));
    requireReopenedHatch(reopened);
    RS_Hatch* read = firstHatch(reopened);
    CHECK(countHatchEdges(*read, RS2::EntityLine) == 1);
    CHECK(countHatchEdges(*read, RS2::EntitySpline) == 1);
    CHECK(countHatchEdges(*read, RS2::EntitySplinePoints) == 0);
    RS_Spline* restored = firstSpline(*read);
    REQUIRE(restored);
    requireSplineSource(*restored, *source);
    CHECK_FALSE(splineClosed(*read));
    CHECK(nearestStrokeDistance(*read, locus) <= 1e-3);
}

TEST_CASE("A fit-point hatch spline stays LC_SplinePoints and a control-net edge reopens as RS_Spline",
          "[hatch][h3][dxf][spline][fit]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h3_fit_point_dxf");

    const auto fitFile = out.file("fit_point.dxf");
    writeFile(fitFile, fitPointSplineLineHatchDxf());
    RS_Graphic fitGraphic;
    REQUIRE(lc::test::importDrawing(fitGraphic, fitFile, RS2::FormatDXFRW));
    requireReopenedHatch(fitGraphic);
    RS_Hatch* fitHatch = firstHatch(fitGraphic);
    CHECK(countHatchEdges(*fitHatch, RS2::EntitySplinePoints) == 1);
    CHECK(countHatchEdges(*fitHatch, RS2::EntitySpline) == 0);
    CHECK(countHatchEdges(*fitHatch, RS2::EntityLine) == 1);
    LC_SplinePoints* fitEdge = firstSplinePoints(*fitHatch);
    REQUIRE(fitEdge);
    CHECK_FALSE(fitEdge->getData().useControlPoints);
    REQUIRE(fitEdge->getData().splinePoints.size() == 5);
    CHECK(fitEdge->getData().splinePoints.front().x == Catch::Approx(-1.0));
    CHECK(fitEdge->getData().splinePoints.front().y == Catch::Approx(0.0));
    CHECK(fitEdge->getData().splinePoints.back().x == Catch::Approx(1.0));
    CHECK(fitEdge->getData().splinePoints.back().y == Catch::Approx(0.0));
    CHECK(fitHatch->getTotalArea() > 0.0);

    const auto controlFile = out.file("control_net.dxf");
    writeFile(controlFile, controlNetSplineLineHatchDxf());
    RS_Graphic controlGraphic;
    REQUIRE(lc::test::importDrawing(controlGraphic, controlFile, RS2::FormatDXFRW));
    requireReopenedHatch(controlGraphic);
    RS_Hatch* controlHatch = firstHatch(controlGraphic);
    CHECK(countHatchEdges(*controlHatch, RS2::EntitySpline) == 1);
    CHECK(countHatchEdges(*controlHatch, RS2::EntitySplinePoints) == 0);
    CHECK(countHatchEdges(*controlHatch, RS2::EntityLine) == 1);
    RS_Spline* controlEdge = firstSpline(*controlHatch);
    REQUIRE(controlEdge);
    CHECK(controlEdge->getDegree() == 2);
    REQUIRE(controlEdge->getData().controlPoints.size() == 3);
    CHECK(controlEdge->getData().controlPoints.front().x == Catch::Approx(-1.0));
    CHECK(controlEdge->getData().controlPoints.back().x == Catch::Approx(1.0));
    CHECK(controlHatch->getTotalArea() > 0.0);
}

TEST_CASE("A rectangle island in one source container exports two loops and reopens from DXF",
          "[hatch][h3][dxf][island]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = solidGraphic();
    RS_Hatch* hatch = addSolidHatch(*graphic);
    addIslandBoundary(*hatch, 0, 0, 6, 6, 2, 2, 4, 4);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    CHECK(sourceLoops(*hatch).size() == 1);
    CHECK(hatch->countAllLoops() == 2);
    CHECK(hatch->getTotalArea() == Catch::Approx(32.0).margin(1e-9));

    const auto exported = hatch->exportLoops();
    REQUIRE(exported.size() == 2);
    CHECK(countAtomic(*exported[0].edges, RS2::EntityLine) == 4);
    CHECK(countAtomic(*exported[1].edges, RS2::EntityLine) == 4);

    lc::test::OutputDirectory out("h3_island_dxf");
    const auto file = out.file("island.dxf");
    REQUIRE(lc::test::exportDrawing(*graphic, file, RS2::FormatDXFRW2013));
    const auto records = lc::test::dxfRecords(file, "HATCH");
    REQUIRE(records.size() == 1);
    CHECK(records.front().own(91) == std::vector<std::string>{"2"});
    CHECK(records.front().own(72).size() == 8);

    RS_Graphic reopened;
    REQUIRE(lc::test::importDrawing(reopened, file, RS2::FormatDXFRW));
    requireReopenedHatch(reopened);
    RS_Hatch* read = firstHatch(reopened);
    CHECK(read->countAllLoops() == 2);
    CHECK(sourceLoops(*read).size() == 2);
    CHECK(countHatchEdges(*read, RS2::EntityLine) == 8);
    CHECK(read->getTotalArea() == Catch::Approx(32.0).margin(1e-6));
}

TEST_CASE("A hatch with a hole keeps both loops on DXF reopen",
          "[hatch][h3][dxf][hole]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = solidGraphic();
    RS_Hatch* hatch = addSolidHatch(*graphic);
    auto* outer = new RS_EntityContainer(hatch);
    addRect(*outer, {0, 0}, {6, 0}, {6, 6}, {0, 6});
    hatch->addEntity(outer);
    auto* hole = new RS_EntityContainer(hatch);
    addRect(*hole, {2, 2}, {2, 4}, {4, 4}, {4, 2});
    hatch->addEntity(hole);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    CHECK(hatch->countAllLoops() == 2);
    CHECK(hatch->getTotalArea() == Catch::Approx(32.0).margin(1e-9));

    const auto exported = hatch->exportLoops();
    REQUIRE(exported.size() == 2);
    CHECK(countAtomic(*exported[0].edges, RS2::EntityLine) == 4);
    CHECK(countAtomic(*exported[1].edges, RS2::EntityLine) == 4);

    lc::test::OutputDirectory out("h3_hole_dxf");
    const auto file = out.file("hole.dxf");
    REQUIRE(lc::test::exportDrawing(*graphic, file, RS2::FormatDXFRW2013));
    const auto records = lc::test::dxfRecords(file, "HATCH");
    REQUIRE(records.size() == 1);
    CHECK(records.front().own(91) == std::vector<std::string>{"2"});
    CHECK(records.front().own(72).size() == 8);

    RS_Graphic reopened;
    REQUIRE(lc::test::importDrawing(reopened, file, RS2::FormatDXFRW));
    requireReopenedHatch(reopened);
    RS_Hatch* read = firstHatch(reopened);
    CHECK(read->countAllLoops() == 2);
    CHECK(sourceLoops(*read).size() == 2);
    CHECK(countHatchEdges(*read, RS2::EntityLine) == 8);
    CHECK(read->getTotalArea() == Catch::Approx(32.0).margin(1e-6));
}

TEST_CASE("Two spline loops keep independent loci knots and periodic flags on DXF reopen",
          "[hatch][h3][dxf][spline][hole]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;

    auto makeDrawing = [](const std::vector<double>& weights) {
        auto graphic = solidGraphic();
        RS_Hatch* hatch = addSolidHatch(*graphic);
        auto* outer = new RS_EntityContainer(hatch);
        outer->addEntity(closedBoxSpline(outer, 3, weights,
            {{0.0, 0.0}, {60.0, 0.0}, {60.0, 40.0}, {0.0, 40.0}}));
        hatch->addEntity(outer);
        auto* hole = new RS_EntityContainer(hatch);
        hole->addEntity(closedBoxSpline(hole, 2, {},
            {{20.0, 10.0}, {40.0, 10.0}, {40.0, 30.0}, {20.0, 30.0}}));
        hatch->addEntity(hole);
        hatch->update();
        REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
        return graphic;
    };

    auto polynomial = makeDrawing({});
    auto rational = makeDrawing({1.0, 0.5, 1.0, 2.0});
    RS_Hatch* polyHatch = firstHatch(*polynomial);
    RS_Hatch* ratHatch = firstHatch(*rational);
    REQUIRE(polyHatch);
    REQUIRE(ratHatch);
    CHECK(polyHatch->countAllLoops() == 2);
    CHECK(ratHatch->countAllLoops() == 2);
    RS_Spline* polyOuter = splineOfDegree(*polyHatch, 3);
    RS_Spline* polyHole = splineOfDegree(*polyHatch, 2);
    RS_Spline* ratOuter = splineOfDegree(*ratHatch, 3);
    RS_Spline* ratHole = splineOfDegree(*ratHatch, 2);
    REQUIRE(polyOuter);
    REQUIRE(polyHole);
    REQUIRE(ratOuter);
    REQUIRE(ratHole);
    const RS_Vector polyLocus = splineStrokeOf(*polyOuter)[
        splineStrokeOf(*polyOuter).size() / 4];
    const RS_Vector ratLocus = splineStrokeOf(*ratOuter)[
        splineStrokeOf(*ratOuter).size() / 4];
    CHECK(polyLocus.distanceTo(ratLocus) > 1e-6);

    lc::test::OutputDirectory out("h3_two_splines_dxf");
    const auto polyFile = out.file("poly.dxf");
    const auto ratFile = out.file("rat.dxf");
    REQUIRE(lc::test::exportDrawing(*polynomial, polyFile, RS2::FormatDXFRW2013));
    REQUIRE(lc::test::exportDrawing(*rational, ratFile, RS2::FormatDXFRW2013));

    const auto polyRecords = lc::test::dxfRecords(polyFile, "HATCH");
    const auto ratRecords = lc::test::dxfRecords(ratFile, "HATCH");
    REQUIRE(polyRecords.size() == 1);
    REQUIRE(ratRecords.size() == 1);
    CHECK(polyRecords.front().own(91) == std::vector<std::string>{"2"});
    CHECK(ratRecords.front().own(91) == std::vector<std::string>{"2"});
    CHECK(polyRecords.front().own(72) == std::vector<std::string>{"4", "4"});
    CHECK(ratRecords.front().own(72) == std::vector<std::string>{"4", "4"});
    REQUIRE(polyRecords.front().own(74).size() == 2);
    REQUIRE(ratRecords.front().own(74).size() == 2);
    CHECK(polyRecords.front().own(74)[0] == "1");
    CHECK(polyRecords.front().own(74)[1] == "1");
    CHECK(ratRecords.front().own(74)[0] == "1");
    CHECK(ratRecords.front().own(42).size() > 0);
    CHECK(polyRecords.front().own(42).empty());
    CHECK(polyRecords.front().own(40).size() > 0);
    CHECK(ratRecords.front().own(40).size() > 0);

    RS_Graphic polyReopened;
    RS_Graphic ratReopened;
    REQUIRE(lc::test::importDrawing(polyReopened, polyFile, RS2::FormatDXFRW));
    REQUIRE(lc::test::importDrawing(ratReopened, ratFile, RS2::FormatDXFRW));
    requireReopenedHatch(polyReopened);
    requireReopenedHatch(ratReopened);
    RS_Hatch* polyRead = firstHatch(polyReopened);
    RS_Hatch* ratRead = firstHatch(ratReopened);
    CHECK(polyRead->countAllLoops() == 2);
    CHECK(ratRead->countAllLoops() == 2);
    CHECK(countHatchEdges(*polyRead, RS2::EntitySpline) == 2);
    CHECK(countHatchEdges(*ratRead, RS2::EntitySpline) == 2);
    CHECK(countHatchEdges(*polyRead, RS2::EntitySplinePoints) == 0);
    CHECK(countHatchEdges(*ratRead, RS2::EntitySplinePoints) == 0);
    RS_Spline* polyOuterRead = splineOfDegree(*polyRead, 3);
    RS_Spline* polyHoleRead = splineOfDegree(*polyRead, 2);
    RS_Spline* ratOuterRead = splineOfDegree(*ratRead, 3);
    RS_Spline* ratHoleRead = splineOfDegree(*ratRead, 2);
    REQUIRE(polyOuterRead);
    REQUIRE(polyHoleRead);
    REQUIRE(ratOuterRead);
    REQUIRE(ratHoleRead);
    requireSplineSource(*polyOuterRead, *polyOuter);
    requireSplineSource(*polyHoleRead, *polyHole);
    requireSplineSource(*ratOuterRead, *ratOuter);
    requireSplineSource(*ratHoleRead, *ratHole);
    CHECK(splineClosed(*polyRead));
    CHECK(splineClosed(*ratRead));
    CHECK(nearestStrokeDistanceOf(*polyOuterRead, polyLocus) <= 5e-2);
    CHECK(nearestStrokeDistanceOf(*ratOuterRead, ratLocus) <= 5e-2);
    CHECK(polyLocus.distanceTo(ratLocus) > 1e-6);
    CHECK(nearestStrokeDistanceOf(*polyOuterRead, ratLocus) > 1e-3);
    CHECK(nearestStrokeDistanceOf(*ratOuterRead, polyLocus) > 1e-3);
}

TEST_CASE("A cloned mixed hatch still reopens from DXF",
          "[hatch][h3][dxf][clone]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = solidGraphic();
    RS_Hatch* hatch = addSolidHatch(*graphic);
    auto* loop = new RS_EntityContainer(hatch);
    RS_SplineData data(2, false);
    data.controlPoints = {{0.0, 0.0}, {2.0, 4.0}, {4.0, 0.0}};
    data.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    data.weights = {1.0, 2.5, 1.0};
    loop->addEntity(new RS_Spline(loop, data));
    loop->addEntity(new RS_Line(loop, {4.0, 0.0}, {0.0, 0.0}));
    hatch->addEntity(loop);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);

    std::unique_ptr<RS_Hatch> cloned(static_cast<RS_Hatch*>(hatch->clone()));
    REQUIRE(cloned);
    CHECK(cloned->getUpdateError() == RS_Hatch::HATCH_OK);
    auto cloneGraphic = solidGraphic();
    cloned->setParent(cloneGraphic.get());
    cloneGraphic->addEntity(cloned.release());

    lc::test::OutputDirectory out("h3_clone_dxf");
    const auto file = out.file("clone.dxf");
    REQUIRE(lc::test::exportDrawing(*cloneGraphic, file, RS2::FormatDXFRW2013));
    RS_Graphic reopened;
    REQUIRE(lc::test::importDrawing(reopened, file, RS2::FormatDXFRW));
    requireReopenedHatch(reopened);
    RS_Hatch* read = firstHatch(reopened);
    CHECK(countHatchEdges(*read, RS2::EntityLine) == 1);
    CHECK(countHatchEdges(*read, RS2::EntitySpline) == 1);
    CHECK(countHatchEdges(*read, RS2::EntitySplinePoints) == 0);
    REQUIRE(firstSpline(*read));
}

TEST_CASE("A moved mixed hatch still reopens from DXF",
          "[hatch][h3][dxf][edit]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h3_move_dxf");
    const auto source = out.file("source.dxf");
    writeText(source, ellipseSectorHatchDxf(20.0, 130.0, false));
    RS_Graphic graphic;
    REQUIRE(lc::test::importDrawing(graphic, source, RS2::FormatDXFRW));
    RS_Hatch* hatch = firstHatch(graphic);
    REQUIRE(hatch);
    hatch->move({5.0, -3.0});
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);

    const auto saved = out.file("saved.dxf");
    REQUIRE(lc::test::exportDrawing(graphic, saved, RS2::FormatDXFRW2013));
    RS_Graphic reopened;
    REQUIRE(lc::test::importDrawing(reopened, saved, RS2::FormatDXFRW));
    requireReopenedHatch(reopened);
    RS_Hatch* read = firstHatch(reopened);
    CHECK(countHatchEdges(*read, RS2::EntityEllipse) == 1);
    CHECK(countHatchEdges(*read, RS2::EntityLine) == 2);
    CHECK(read->getTotalArea() == Catch::Approx(sectorArea(20.0, 130.0)).epsilon(1e-3));
}

TEST_CASE("A 5e-11 hatch gap still fails DXF file status after H3 export changes",
          "[hatch][h3][h2][gap]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h3_gap_dxf");
    const auto file = out.file("gap.dxf");
    writeText(file,
        "0\nSECTION\n2\nENTITIES\n"
        "0\nLINE\n8\n0\n10\n0\n20\n10\n11\n4\n21\n10\n"
        "0\nHATCH\n8\n0\n100\nAcDbEntity\n100\nAcDbHatch\n"
        "10\n0\n20\n0\n30\n0\n210\n0\n220\n0\n230\n1\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n1\n92\n1\n93\n4\n"
        "72\n1\n10\n0\n20\n0\n11\n4\n21\n0\n"
        "72\n1\n10\n4\n20\n0\n11\n4\n21\n3\n"
        "72\n1\n10\n4\n20\n3\n11\n0\n21\n3\n"
        "72\n1\n10\n0\n20\n3\n11\n0\n21\n5e-11\n97\n0\n"
        "75\n0\n76\n1\n98\n0\n"
        "0\nLINE\n8\n0\n10\n10\n20\n0\n11\n14\n21\n0\n"
        "0\nENDSEC\n0\nEOF\n");

    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_FilterDXFRW filter;
    CHECK_FALSE(filter.fileImport(graphic, lc::test::toQString(file), RS2::FormatDXFRW));
    CHECK(filter.lastError().contains(QStringLiteral("hatch")));
    CHECK(countType(graphic, RS2::EntityHatch) == 0);
    CHECK(countType(graphic, RS2::EntityLine) == 2);
}

#ifdef DWGSUPPORT
TEST_CASE("Mixed elliptic sector hatches reopen from DWG",
          "[hatch][h3][dwg][ellipse]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h3_sector_dwg");
    const bool ccw = GENERATE(true, false);
    CAPTURE(ccw);
    const auto source = out.file("source.dxf");
    const auto saved = out.file("saved.dwg");
    writeText(source, ellipseSectorHatchDxf(20.0, 130.0, ccw));

    RS_Graphic graphic;
    REQUIRE(lc::test::importDrawing(graphic, source, RS2::FormatDXFRW));
    REQUIRE(firstHatch(graphic));
    REQUIRE(lc::test::exportDrawing(graphic, saved, RS2::FormatDWG2013));

    HatchCapture capture;
    dwgR reader(saved.string().c_str());
    REQUIRE(reader.read(&capture, true));
    REQUIRE(capture.hatchCount == 1);
    REQUIRE(capture.hatch.looplist.size() == 1);
    CHECK(capture.hatch.looplist.front()->objlist.size() == 3);

    RS_Graphic reopened;
    REQUIRE(lc::test::importDrawing(reopened, saved, RS2::FormatDWG));
    requireReopenedHatch(reopened);
    RS_Hatch* read = firstHatch(reopened);
    CHECK(read->getTotalArea() == Catch::Approx(sectorArea(20.0, 130.0)).epsilon(1e-3));
    CHECK(countHatchEdges(*read, RS2::EntityEllipse) == 1);
    CHECK(countHatchEdges(*read, RS2::EntityLine) == 2);
}

TEST_CASE("A mixed spline and line hatch keeps knots weights and locus on DWG reopen",
          "[hatch][h3][dwg][spline]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = solidGraphic();
    RS_Hatch* hatch = addSolidHatch(*graphic);
    auto* loop = new RS_EntityContainer(hatch);
    RS_SplineData data(2, false);
    data.controlPoints = {{0.0, 0.0}, {2.0, 4.0}, {4.0, 0.0}};
    data.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    data.weights = {1.0, 2.5, 1.0};
    loop->addEntity(new RS_Spline(loop, data));
    loop->addEntity(new RS_Line(loop, {4.0, 0.0}, {0.0, 0.0}));
    hatch->addEntity(loop);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    RS_Spline* source = firstSpline(*hatch);
    REQUIRE(source);
    const RS_Vector locus = splineSample(*hatch, 0.5);

    lc::test::OutputDirectory out("h3_spline_line_dwg");
    const auto file = out.file("spline_line.dwg");
    REQUIRE(lc::test::exportDrawing(*graphic, file, RS2::FormatDWG2013));

    HatchCapture capture;
    dwgR reader(file.string().c_str());
    REQUIRE(reader.read(&capture, true));
    REQUIRE(capture.hatchCount == 1);
    REQUIRE(capture.hatch.looplist.size() == 1);
    const auto& edges = capture.hatch.looplist.front()->objlist;
    REQUIRE(edges.size() == 2);
    const DRW_Spline* spline = nullptr;
    int lines = 0;
    for (const auto& edge : edges) {
        if (edge && edge->eType == DRW::SPLINE)
            spline = static_cast<const DRW_Spline*>(edge.get());
        if (edge && edge->eType == DRW::LINE)
            ++lines;
    }
    REQUIRE(spline);
    CHECK(lines == 1);
    CHECK(spline->degree == 2);
    CHECK(spline->knotslist.size() == 6);
    CHECK((spline->flags & 0x3) == 0);
    REQUIRE(spline->controllist.size() == 3);
    CHECK(spline->knotslist[0] == Catch::Approx(0.0));
    CHECK(spline->knotslist[5] == Catch::Approx(1.0));
    const bool fileWeights =
        spline->weightlist.size() == 3 ||
        (spline->controllist.size() == 3 && spline->controllist[1] &&
         spline->controllist[1]->z == Catch::Approx(2.5));
    CHECK(fileWeights);

    RS_Graphic reopened;
    REQUIRE(lc::test::importDrawing(reopened, file, RS2::FormatDWG));
    requireReopenedHatch(reopened);
    RS_Hatch* read = firstHatch(reopened);
    CHECK(countHatchEdges(*read, RS2::EntityLine) == 1);
    CHECK(countHatchEdges(*read, RS2::EntitySpline) == 1);
    CHECK(countHatchEdges(*read, RS2::EntitySplinePoints) == 0);
    RS_Spline* restored = firstSpline(*read);
    REQUIRE(restored);
    requireSplineSource(*restored, *source);
    CHECK_FALSE(splineClosed(*read));
    CHECK(nearestStrokeDistance(*read, locus) <= 1e-3);
}

TEST_CASE("A rectangle island in one source container exports two loops and reopens from DWG",
          "[hatch][h3][dwg][island]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = solidGraphic();
    RS_Hatch* hatch = addSolidHatch(*graphic);
    addIslandBoundary(*hatch, 0, 0, 6, 6, 2, 2, 4, 4);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    CHECK(sourceLoops(*hatch).size() == 1);
    CHECK(hatch->countAllLoops() == 2);

    const auto exported = hatch->exportLoops();
    REQUIRE(exported.size() == 2);
    CHECK(countAtomic(*exported[0].edges, RS2::EntityLine) == 4);
    CHECK(countAtomic(*exported[1].edges, RS2::EntityLine) == 4);

    lc::test::OutputDirectory out("h3_island_dwg");
    const auto file = out.file("island.dwg");
    REQUIRE(lc::test::exportDrawing(*graphic, file, RS2::FormatDWG2013));

    HatchCapture capture;
    dwgR reader(file.string().c_str());
    REQUIRE(reader.read(&capture, true));
    REQUIRE(capture.hatchCount == 1);
    CHECK(capture.hatch.looplist.size() == 2);

    RS_Graphic reopened;
    REQUIRE(lc::test::importDrawing(reopened, file, RS2::FormatDWG));
    requireReopenedHatch(reopened);
    RS_Hatch* read = firstHatch(reopened);
    CHECK(read->countAllLoops() == 2);
    CHECK(countHatchEdges(*read, RS2::EntityLine) == 8);
    CHECK(read->getTotalArea() == Catch::Approx(32.0).margin(1e-6));
}

TEST_CASE("A hatch with a hole keeps both loops on DWG reopen",
          "[hatch][h3][dwg][hole]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = solidGraphic();
    RS_Hatch* hatch = addSolidHatch(*graphic);
    auto* outer = new RS_EntityContainer(hatch);
    addRect(*outer, {0, 0}, {6, 0}, {6, 6}, {0, 6});
    hatch->addEntity(outer);
    auto* hole = new RS_EntityContainer(hatch);
    addRect(*hole, {2, 2}, {2, 4}, {4, 4}, {4, 2});
    hatch->addEntity(hole);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);

    lc::test::OutputDirectory out("h3_hole_dwg");
    const auto file = out.file("hole.dwg");
    REQUIRE(lc::test::exportDrawing(*graphic, file, RS2::FormatDWG2013));

    HatchCapture capture;
    dwgR reader(file.string().c_str());
    REQUIRE(reader.read(&capture, true));
    REQUIRE(capture.hatchCount == 1);
    CHECK(capture.hatch.looplist.size() == 2);

    RS_Graphic reopened;
    REQUIRE(lc::test::importDrawing(reopened, file, RS2::FormatDWG));
    requireReopenedHatch(reopened);
    RS_Hatch* read = firstHatch(reopened);
    CHECK(read->countAllLoops() == 2);
    CHECK(countHatchEdges(*read, RS2::EntityLine) == 8);
    CHECK(read->getTotalArea() == Catch::Approx(32.0).margin(1e-6));
}

TEST_CASE("Two spline loops keep independent loci and periodic flags on DWG reopen",
          "[hatch][h3][dwg][spline][hole]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto makeDrawing = [](const std::vector<double>& weights) {
        auto graphic = solidGraphic();
        RS_Hatch* hatch = addSolidHatch(*graphic);
        auto* outer = new RS_EntityContainer(hatch);
        outer->addEntity(closedBoxSpline(outer, 3, weights,
            {{0.0, 0.0}, {60.0, 0.0}, {60.0, 40.0}, {0.0, 40.0}}));
        hatch->addEntity(outer);
        auto* hole = new RS_EntityContainer(hatch);
        hole->addEntity(closedBoxSpline(hole, 2, {},
            {{20.0, 10.0}, {40.0, 10.0}, {40.0, 30.0}, {20.0, 30.0}}));
        hatch->addEntity(hole);
        hatch->update();
        REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
        return graphic;
    };
    auto polynomial = makeDrawing({});
    auto rational = makeDrawing({1.0, 0.5, 1.0, 2.0});
    RS_Hatch* polyHatch = firstHatch(*polynomial);
    RS_Hatch* ratHatch = firstHatch(*rational);
    REQUIRE(polyHatch);
    REQUIRE(ratHatch);
    RS_Spline* polyOuter = splineOfDegree(*polyHatch, 3);
    RS_Spline* polyHole = splineOfDegree(*polyHatch, 2);
    RS_Spline* ratOuter = splineOfDegree(*ratHatch, 3);
    RS_Spline* ratHole = splineOfDegree(*ratHatch, 2);
    REQUIRE(polyOuter);
    REQUIRE(polyHole);
    REQUIRE(ratOuter);
    REQUIRE(ratHole);
    const RS_Vector polyLocus = splineStrokeOf(*polyOuter)[
        splineStrokeOf(*polyOuter).size() / 4];
    const RS_Vector ratLocus = splineStrokeOf(*ratOuter)[
        splineStrokeOf(*ratOuter).size() / 4];

    lc::test::OutputDirectory out("h3_two_splines_dwg");
    const auto polyFile = out.file("poly.dwg");
    const auto ratFile = out.file("rat.dwg");
    REQUIRE(lc::test::exportDrawing(*polynomial, polyFile, RS2::FormatDWG2013));
    REQUIRE(lc::test::exportDrawing(*rational, ratFile, RS2::FormatDWG2013));

    HatchCapture polyCapture;
    HatchCapture ratCapture;
    dwgR polyReader(polyFile.string().c_str());
    dwgR ratReader(ratFile.string().c_str());
    REQUIRE(polyReader.read(&polyCapture, true));
    REQUIRE(ratReader.read(&ratCapture, true));
    REQUIRE(polyCapture.hatch.looplist.size() == 2);
    REQUIRE(ratCapture.hatch.looplist.size() == 2);
    const auto* polySpline = static_cast<const DRW_Spline*>(
        polyCapture.hatch.looplist.front()->objlist.front().get());
    const auto* ratSpline = static_cast<const DRW_Spline*>(
        ratCapture.hatch.looplist.front()->objlist.front().get());
    REQUIRE(polySpline);
    REQUIRE(ratSpline);
    CHECK((polySpline->flags & 0x3) != 0);
    CHECK((ratSpline->flags & 0x3) != 0);
    CHECK((ratSpline->flags & 0x4) != 0);
    CHECK(polySpline->knotslist.size() > 0);
    const bool rationalWeights =
        ratSpline->weightlist.size() > 0 ||
        (ratSpline->controllist.size() > 1 && ratSpline->controllist[1] &&
         ratSpline->controllist[1]->z != 1.0);
    CHECK(rationalWeights);

    RS_Graphic polyReopened;
    RS_Graphic ratReopened;
    REQUIRE(lc::test::importDrawing(polyReopened, polyFile, RS2::FormatDWG));
    REQUIRE(lc::test::importDrawing(ratReopened, ratFile, RS2::FormatDWG));
    requireReopenedHatch(polyReopened);
    requireReopenedHatch(ratReopened);
    RS_Hatch* polyRead = firstHatch(polyReopened);
    RS_Hatch* ratRead = firstHatch(ratReopened);
    CHECK(polyRead->countAllLoops() == 2);
    CHECK(ratRead->countAllLoops() == 2);
    CHECK(countHatchEdges(*polyRead, RS2::EntitySpline) == 2);
    CHECK(countHatchEdges(*ratRead, RS2::EntitySpline) == 2);
    CHECK(countHatchEdges(*polyRead, RS2::EntitySplinePoints) == 0);
    CHECK(countHatchEdges(*ratRead, RS2::EntitySplinePoints) == 0);
    RS_Spline* polyOuterRead = splineOfDegree(*polyRead, 3);
    RS_Spline* polyHoleRead = splineOfDegree(*polyRead, 2);
    RS_Spline* ratOuterRead = splineOfDegree(*ratRead, 3);
    RS_Spline* ratHoleRead = splineOfDegree(*ratRead, 2);
    REQUIRE(polyOuterRead);
    REQUIRE(polyHoleRead);
    REQUIRE(ratOuterRead);
    REQUIRE(ratHoleRead);
    requireSplineSource(*polyOuterRead, *polyOuter);
    requireSplineSource(*polyHoleRead, *polyHole);
    requireSplineSource(*ratOuterRead, *ratOuter);
    requireSplineSource(*ratHoleRead, *ratHole);
    CHECK(splineClosed(*polyRead));
    CHECK(splineClosed(*ratRead));
    CHECK(nearestStrokeDistanceOf(*polyOuterRead, polyLocus) <= 5e-2);
    CHECK(nearestStrokeDistanceOf(*ratOuterRead, ratLocus) <= 5e-2);
    CHECK(polyLocus.distanceTo(ratLocus) > 1e-6);
    CHECK(nearestStrokeDistanceOf(*polyOuterRead, ratLocus) > 1e-3);
    CHECK(nearestStrokeDistanceOf(*ratOuterRead, polyLocus) > 1e-3);
}
#endif
