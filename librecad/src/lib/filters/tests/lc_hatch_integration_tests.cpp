/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// H5: hatch reopen across old and supported DWG versions, plus malformed
// hatch output that must still fail file status.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <QString>

#include "lc_filtertestsupport.h"
#include "rs_filterdxfrw.h"
#include "rs_graphic.h"
#include "rs_hatch.h"
#include "rs_line.h"
#include "rs_spline.h"

namespace {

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
        if (entity != nullptr && entity->rtti() == type)
            ++count;
    }
    return count;
}

int countHatchEdges(RS_Hatch& hatch, RS2::EntityType type) {
    int count = 0;
    for (RS_Entity* entity : hatch) {
        if (entity == nullptr || !entity->isContainer() ||
            entity->getFlag(RS2::FlagHatchChild))
            continue;
        for (RS_Entity* edge : *static_cast<RS_EntityContainer*>(entity)) {
            if (edge != nullptr && edge->rtti() == type)
                ++count;
        }
    }
    return count;
}

RS_Spline* firstSpline(RS_Hatch& hatch) {
    for (RS_Entity* entity : hatch) {
        if (entity == nullptr || !entity->isContainer() ||
            entity->getFlag(RS2::FlagHatchChild))
            continue;
        for (RS_Entity* edge : *static_cast<RS_EntityContainer*>(entity)) {
            if (auto* spline = dynamic_cast<RS_Spline*>(edge))
                return spline;
        }
    }
    return nullptr;
}

std::vector<RS_Vector> splineStroke(RS_Spline& spline) {
    std::vector<RS_Vector> points;
    spline.fillStrokePoints(64, points);
    REQUIRE(points.size() > 8);
    return points;
}

double nearestStrokeDistance(RS_Spline& spline, const RS_Vector& point) {
    double best = RS_MAXDOUBLE;
    for (const RS_Vector& sample : splineStroke(spline))
        best = std::min(best, sample.distanceTo(point));
    return best;
}

void writeText(const std::filesystem::path& file, const std::string& text) {
    std::ofstream out(file);
    REQUIRE(out);
    out << text;
}

std::string readText(const std::filesystem::path& file) {
    std::ifstream in(file);
    REQUIRE(in);
    return std::string(std::istreambuf_iterator<char>(in),
                       std::istreambuf_iterator<char>());
}

std::string trimDxfToken(const std::string& text) {
    std::size_t begin = 0;
    while (begin < text.size()
           && std::isspace(static_cast<unsigned char>(text[begin])))
        ++begin;
    std::size_t end = text.size();
    while (end > begin
           && std::isspace(static_cast<unsigned char>(text[end - 1])))
        --end;
    return text.substr(begin, end - begin);
}

std::string upperDxfToken(std::string text) {
    for (char& ch : text)
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return text;
}

std::string repeatStandardLineTypes(const std::string& dxf) {
    std::istringstream in(dxf);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        lines.push_back(line);
    }

    std::ostringstream out;
    int copies = 0;
    for (std::size_t i = 0; i < lines.size();) {
        const bool recordStart = i + 1 < lines.size()
            && trimDxfToken(lines[i]) == "0"
            && upperDxfToken(trimDxfToken(lines[i + 1])) == "LTYPE";
        if (!recordStart) {
            out << lines[i] << '\n';
            ++i;
            continue;
        }

        std::size_t end = i + 2;
        std::string name;
        while (end + 1 < lines.size() && trimDxfToken(lines[end]) != "0") {
            if (trimDxfToken(lines[end]) == "2")
                name = upperDxfToken(trimDxfToken(lines[end + 1]));
            end += 2;
        }
        for (std::size_t j = i; j < end; ++j)
            out << lines[j] << '\n';
        if (name == "BYBLOCK" || name == "BYLAYER") {
            for (std::size_t j = i; j < end; ++j)
                out << lines[j] << '\n';
            ++copies;
        }
        i = end;
    }
    REQUIRE(copies >= 2);
    return out.str();
}

std::string writeHatchSplineWeightsAsGroup40(const std::string& dxf) {
    std::istringstream in(dxf);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        lines.push_back(line);
    }

    std::ostringstream out;
    bool inHatch = false;
    bool inSplineEdge = false;
    int knotsExpected = -1;
    int knotsSeen = 0;
    int rewritten = 0;
    for (std::size_t i = 0; i + 1 < lines.size(); i += 2) {
        const std::string code = trimDxfToken(lines[i]);
        const std::string value = trimDxfToken(lines[i + 1]);
        if (code == "0") {
            inHatch = upperDxfToken(value) == "HATCH";
            inSplineEdge = false;
            knotsExpected = -1;
            knotsSeen = 0;
        } else if (inHatch && code == "72") {
            inSplineEdge = value == "4";
            knotsExpected = -1;
            knotsSeen = 0;
        } else if (inSplineEdge && code == "95") {
            knotsExpected = std::stoi(value);
            knotsSeen = 0;
        } else if (inSplineEdge && code == "40") {
            ++knotsSeen;
        }

        if (inSplineEdge && knotsExpected >= 0 && knotsSeen >= knotsExpected
            && code == "42") {
            out << "40\n" << lines[i + 1] << '\n';
            ++rewritten;
        } else {
            out << lines[i] << '\n' << lines[i + 1] << '\n';
        }
    }
    if (lines.size() % 2 == 1)
        out << lines.back() << '\n';
    REQUIRE(rewritten >= 3);
    return out.str();
}

void checkSplineLineHatch(RS_Hatch& hatch, const std::vector<double>& knots,
                          const std::vector<double>& weights,
                          const RS_Vector& locus, double area) {
    CHECK(hatch.getUpdateError() == RS_Hatch::HATCH_OK);
    CHECK(countHatchEdges(hatch, RS2::EntityLine) == 1);
    CHECK(countHatchEdges(hatch, RS2::EntitySpline) == 1);
    CHECK(countHatchEdges(hatch, RS2::EntitySplinePoints) == 0);
    RS_Spline* restored = firstSpline(hatch);
    REQUIRE(restored);
    CHECK(restored->getDegree() == 2);
    CHECK_FALSE(restored->isClosed());
    REQUIRE(restored->getData().knotslist.size() == knots.size());
    for (std::size_t i = 0; i < knots.size(); ++i)
        CHECK(restored->getData().knotslist[i] == Catch::Approx(knots[i]).margin(1e-9));
    REQUIRE(restored->getData().weights.size() == weights.size());
    for (std::size_t i = 0; i < weights.size(); ++i)
        CHECK(restored->getData().weights[i] == Catch::Approx(weights[i]).margin(1e-9));
    CHECK(nearestStrokeDistance(*restored, locus) <= 1e-3);
    CHECK(hatch.getTotalArea() == Catch::Approx(area).margin(1e-6));
}

std::unique_ptr<RS_Graphic> splineLineGraphic() {
    auto graphic = std::make_unique<RS_Graphic>();
    graphic->initForNewDocument();
    auto* hatch = new RS_Hatch(graphic.get(),
        RS_HatchData(true, 1.0, 0.0, QStringLiteral("SOLID")));
    auto* loop = new RS_EntityContainer(hatch);
    RS_SplineData data(2, false);
    data.controlPoints = {{0.0, 0.0}, {2.0, 4.0}, {4.0, 0.0}};
    data.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    data.weights = {1.0, 2.5, 1.0};
    loop->addEntity(new RS_Spline(loop, data));
    loop->addEntity(new RS_Line(loop, {4.0, 0.0}, {0.0, 0.0}));
    hatch->addEntity(loop);
    graphic->addEntity(hatch);
    hatch->update();
    REQUIRE(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
    return graphic;
}

} // namespace

TEST_CASE("A mixed spline and line hatch reopens from DXF",
          "[hatch][h5][dxf][spline]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = splineLineGraphic();
    RS_Hatch* hatch = firstHatch(*graphic);
    REQUIRE(hatch);
    RS_Spline* source = firstSpline(*hatch);
    REQUIRE(source);
    const auto knots = source->getData().knotslist;
    const auto weights = source->getData().weights;
    const auto stroke = splineStroke(*source);
    const RS_Vector locus = stroke[stroke.size() / 2];
    const double area = hatch->getTotalArea();

    lc::test::OutputDirectory dxfOut("h5_spline_line_dxf");
    const auto file = dxfOut.file("spline_line.dxf");
    REQUIRE(lc::test::exportDrawing(*graphic, file, RS2::FormatDXFRW2013));

    RS_Graphic reopened;
    reopened.initForNewDocument();
    REQUIRE(lc::test::importDrawing(reopened, file, RS2::FormatDXFRW));
    RS_Hatch* read = firstHatch(reopened);
    REQUIRE(read);
    checkSplineLineHatch(*read, knots, weights, locus, area);
}

TEST_CASE("A mixed spline hatch reopens after repeated standard LTYPE records",
          "[hatch][h5][dxf][spline][ltype]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = splineLineGraphic();
    RS_Hatch* hatch = firstHatch(*graphic);
    REQUIRE(hatch);
    RS_Spline* source = firstSpline(*hatch);
    REQUIRE(source);
    const auto knots = source->getData().knotslist;
    const auto weights = source->getData().weights;
    const auto stroke = splineStroke(*source);
    const RS_Vector locus = stroke[stroke.size() / 2];
    const double area = hatch->getTotalArea();

    lc::test::OutputDirectory out("h5_repeated_ltype_dxf");
    const auto sourceFile = out.file("spline_line.dxf");
    REQUIRE(lc::test::exportDrawing(*graphic, sourceFile, RS2::FormatDXFRW2013));
    const auto repeatedFile = out.file("spline_line_repeated_ltype.dxf");
    writeText(repeatedFile, repeatStandardLineTypes(readText(sourceFile)));

    RS_Graphic reopened;
    reopened.initForNewDocument();
    REQUIRE(lc::test::importDrawing(reopened, repeatedFile, RS2::FormatDXFRW));
    RS_Hatch* read = firstHatch(reopened);
    REQUIRE(read);
    checkSplineLineHatch(*read, knots, weights, locus, area);
}

TEST_CASE("A mixed spline hatch reopens when weights use LibreDWG group 40",
          "[hatch][h5][dxf][spline][weight]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = splineLineGraphic();
    RS_Hatch* hatch = firstHatch(*graphic);
    REQUIRE(hatch);
    RS_Spline* source = firstSpline(*hatch);
    REQUIRE(source);
    const auto knots = source->getData().knotslist;
    const auto weights = source->getData().weights;
    const auto stroke = splineStroke(*source);
    const RS_Vector locus = stroke[stroke.size() / 2];
    const double area = hatch->getTotalArea();

    lc::test::OutputDirectory out("h5_libredwg_weight_dxf");
    const auto sourceFile = out.file("spline_line.dxf");
    REQUIRE(lc::test::exportDrawing(*graphic, sourceFile, RS2::FormatDXFRW2013));
    const auto rewrittenFile = out.file("spline_line_group40_weights.dxf");
    writeText(rewrittenFile, writeHatchSplineWeightsAsGroup40(readText(sourceFile)));

    RS_Graphic reopened;
    reopened.initForNewDocument();
    REQUIRE(lc::test::importDrawing(reopened, rewrittenFile, RS2::FormatDXFRW));
    RS_Hatch* read = firstHatch(reopened);
    REQUIRE(read);
    checkSplineLineHatch(*read, knots, weights, locus, area);
}

#ifdef DWGSUPPORT
TEST_CASE("A mixed spline and line hatch reopens from old and supported DWG versions",
          "[hatch][h5][dwg][spline]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = splineLineGraphic();
    RS_Hatch* hatch = firstHatch(*graphic);
    REQUIRE(hatch);
    RS_Spline* source = firstSpline(*hatch);
    REQUIRE(source);
    const auto knots = source->getData().knotslist;
    const auto weights = source->getData().weights;
    const auto stroke = splineStroke(*source);
    const RS_Vector locus = stroke[stroke.size() / 2];
    const double area = hatch->getTotalArea();

    lc::test::OutputDirectory dxfOut("h5_spline_line_dxf");
    REQUIRE(lc::test::exportDrawing(*graphic, dxfOut.file("spline_line.dxf"),
                                    RS2::FormatDXFRW2013));

    const RS2::FormatType formats[] = {
        RS2::FormatDWG, RS2::FormatDWG2004, RS2::FormatDWG2007,
        RS2::FormatDWG2010, RS2::FormatDWG2013, RS2::FormatDWG2018
    };
    for (const RS2::FormatType format : formats) {
        CAPTURE(static_cast<int>(format));
        lc::test::OutputDirectory out("h5_spline_line_dwg");
        const auto file = out.file("spline_line_" + std::to_string(static_cast<int>(format)) + ".dwg");
        REQUIRE(lc::test::exportDrawing(*graphic, file, format));

        RS_Graphic reopened;
        reopened.initForNewDocument();
        REQUIRE(lc::test::importDrawing(reopened, file, RS2::FormatDWG));
        RS_Hatch* read = firstHatch(reopened);
        REQUIRE(read);
        CHECK(read->getUpdateError() == RS_Hatch::HATCH_OK);
        CHECK(countHatchEdges(*read, RS2::EntityLine) == 1);
        CHECK(countHatchEdges(*read, RS2::EntitySpline) == 1);
        CHECK(countHatchEdges(*read, RS2::EntitySplinePoints) == 0);
        RS_Spline* restored = firstSpline(*read);
        REQUIRE(restored);
        CHECK(restored->getDegree() == 2);
        CHECK_FALSE(restored->isClosed());
        REQUIRE(restored->getData().knotslist.size() == knots.size());
        for (std::size_t i = 0; i < knots.size(); ++i)
            CHECK(restored->getData().knotslist[i] == Catch::Approx(knots[i]).margin(1e-9));
        REQUIRE(restored->getData().weights.size() == weights.size());
        for (std::size_t i = 0; i < weights.size(); ++i)
            CHECK(restored->getData().weights[i] == Catch::Approx(weights[i]).margin(1e-9));
        CHECK(nearestStrokeDistance(*restored, locus) <= 1e-3);
        CHECK(read->getTotalArea() == Catch::Approx(area).margin(1e-6));
    }
}
#endif

TEST_CASE("A malformed hatch boundary still fails DXF file status",
          "[hatch][h5][malformed]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h5_malformed_dxf");
    const auto file = out.file("empty_hatch.dxf");
    writeText(file,
        "0\nSECTION\n2\nENTITIES\n"
        "0\nLINE\n8\n0\n10\n0\n20\n10\n11\n4\n21\n10\n"
        "0\nHATCH\n8\n0\n100\nAcDbEntity\n100\nAcDbHatch\n"
        "10\n0\n20\n0\n30\n0\n210\n0\n220\n0\n230\n1\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n0\n"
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

TEST_CASE("A 5e-11 hatch gap still fails DXF file status on the H5 candidate",
          "[hatch][h5][malformed][gap]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h5_gap_dxf");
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

TEST_CASE("LibreDWG hatch DXF conversions recover the spline boundary",
          "[hatch][h5][libredwg][dxf][spline]") {
    const char* directory = std::getenv("LC_H5_LIBREDWG_DIR");
    if (directory == nullptr || *directory == '\0')
        SKIP("LC_H5_LIBREDWG_DIR unset");
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    auto graphic = splineLineGraphic();
    RS_Hatch* hatch = firstHatch(*graphic);
    REQUIRE(hatch);
    RS_Spline* source = firstSpline(*hatch);
    REQUIRE(source);
    const auto knots = source->getData().knotslist;
    const auto weights = source->getData().weights;
    const auto stroke = splineStroke(*source);
    const RS_Vector locus = stroke[stroke.size() / 2];
    const double area = hatch->getTotalArea();

    int files = 0;
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (!entry.is_regular_file())
            continue;
        const auto path = entry.path();
        const auto ext = path.extension().string();
        if (ext != ".dxf" && ext != ".DXF")
            continue;
        CAPTURE(path.string());
        RS_Graphic reopened;
        reopened.initForNewDocument();
        RS_FilterDXFRW filter;
        const bool imported = filter.fileImport(
            reopened, lc::test::toQString(path), RS2::FormatDXFRW);
        CAPTURE(filter.lastError().toStdString());
        REQUIRE(imported);
        RS_Hatch* read = firstHatch(reopened);
        REQUIRE(read);
        checkSplineLineHatch(*read, knots, weights, locus, area);
        ++files;
    }
    REQUIRE(files > 0);
}

TEST_CASE("Independent-reader hatch files reopen with a hatch",
          "[hatch][h5-reader][reader]") {
    const char* directory = std::getenv("LC_H5_READER_DIR");
    if (directory == nullptr || *directory == '\0')
        SKIP("LC_H5_READER_DIR unset");
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    int files = 0;
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (!entry.is_regular_file())
            continue;
        const auto path = entry.path();
        const auto ext = path.extension().string();
        RS2::FormatType format = RS2::FormatDXFRW;
#ifdef DWGSUPPORT
        if (ext == ".dwg" || ext == ".DWG")
            format = RS2::FormatDWG;
        else
#endif
        if (ext != ".dxf" && ext != ".DXF")
            continue;
        CAPTURE(path.string());
        RS_Graphic graphic;
        graphic.initForNewDocument();
        RS_FilterDXFRW filter;
        const bool imported = filter.fileImport(graphic, lc::test::toQString(path), format);
        CAPTURE(filter.lastError().toStdString());
        REQUIRE(imported);
        RS_Hatch* hatch = firstHatch(graphic);
        REQUIRE(hatch);
        CHECK(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
        CHECK(std::isfinite(hatch->getTotalArea()));
        ++files;
    }
    REQUIRE(files > 0);
}
