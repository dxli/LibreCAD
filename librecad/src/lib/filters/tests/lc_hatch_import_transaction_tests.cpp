/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
// H2: DXF/DWG hatch import stages loops off the document, attaches only a
// validated hatch, and fails file status when a hatch is lost.

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include <QString>

#include "drw_base.h"
#include "drw_entities.h"
#include "lc_drwnullinterface.h"
#include "lc_filtertestsupport.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "rs_block.h"
#include "rs_fileio.h"
#include "rs_filterdxfrw.h"
#include "rs_graphic.h"
#include "rs_hatch.h"
#include "rs_insert.h"
#include "rs_line.h"
#include "rs_undo.h"

namespace {

class UndoGraphic : public RS_Graphic {
public:
    using RS_Undo::countUndoCycles;
};

int countType(const RS_EntityContainer& container, RS2::EntityType type) {
    int count = 0;
    for (RS_Entity* entity : container) {
        if (entity != nullptr && entity->rtti() == type) ++count;
    }
    return count;
}

RS_Hatch* firstHatch(RS_EntityContainer& container) {
    for (RS_Entity* entity : container) {
        if (entity != nullptr && entity->rtti() == RS2::EntityHatch)
            return static_cast<RS_Hatch*>(entity);
    }
    return nullptr;
}

void writeFile(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path);
    REQUIRE(out);
    out << text;
    REQUIRE(out.good());
}

std::string hatchEdges(const std::string& lastY) {
    return std::string(
        "92\n1\n93\n4\n"
        "72\n1\n10\n0\n20\n0\n11\n4\n21\n0\n"
        "72\n1\n10\n4\n20\n0\n11\n4\n21\n3\n"
        "72\n1\n10\n4\n20\n3\n11\n0\n21\n3\n"
        "72\n1\n10\n0\n20\n3\n11\n0\n21\n") + lastY + "\n97\n0\n";
}

std::string hatchEntity(const std::string& lastY) {
    return std::string(
        "0\nHATCH\n8\n0\n100\nAcDbEntity\n100\nAcDbHatch\n"
        "10\n0\n20\n0\n30\n0\n210\n0\n220\n0\n230\n1\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n1\n") + hatchEdges(lastY) +
        "75\n0\n76\n1\n98\n0\n";
}

std::string emptyHatchEntity() {
    return
        "0\nHATCH\n8\n0\n100\nAcDbEntity\n100\nAcDbHatch\n"
        "10\n0\n20\n0\n30\n0\n210\n0\n220\n0\n230\n1\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n0\n75\n0\n76\n1\n98\n0\n";
}

std::string unsupportedSplineHatchEntity() {
    return
        "0\nHATCH\n8\n0\n100\nAcDbEntity\n100\nAcDbHatch\n"
        "10\n0\n20\n0\n30\n0\n210\n0\n220\n0\n230\n1\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n1\n92\n1\n93\n1\n"
        "72\n4\n94\n4\n73\n0\n74\n0\n95\n10\n96\n5\n"
        "40\n0\n40\n0\n40\n0\n40\n0\n40\n0\n"
        "40\n1\n40\n1\n40\n1\n40\n1\n40\n1\n"
        "10\n0\n20\n0\n10\n4\n20\n0\n10\n4\n20\n3\n"
        "10\n0\n20\n3\n10\n0\n20\n0\n97\n0\n"
        "75\n0\n76\n1\n98\n0\n";
}

std::string splineLineSeamHatchEntity(const std::string& lineStartY) {
    return std::string(
        "0\nHATCH\n8\n0\n100\nAcDbEntity\n100\nAcDbHatch\n"
        "10\n0\n20\n0\n30\n0\n210\n0\n220\n0\n230\n1\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n1\n92\n1\n93\n2\n"
        "72\n4\n94\n2\n73\n0\n74\n0\n95\n6\n96\n3\n"
        "40\n0\n40\n0\n40\n0\n40\n1\n40\n1\n40\n1\n"
        "10\n-1\n20\n0\n10\n0\n20\n0.5\n10\n1\n20\n0\n97\n0\n"
        "72\n1\n10\n1\n20\n") + lineStartY +
        "\n11\n-1\n21\n0\n97\n0\n"
        "75\n0\n76\n1\n98\n0\n";
}

std::string lineEntity(double x1, double y1, double x2, double y2) {
    return "0\nLINE\n8\n0\n10\n" + std::to_string(x1) + "\n20\n" +
           std::to_string(y1) + "\n11\n" + std::to_string(x2) + "\n21\n" +
           std::to_string(y2) + "\n";
}

std::string dxfDocument(const std::string& entities, const std::string& blocks = {}) {
    std::string text =
        "0\nSECTION\n2\nHEADER\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n0\nTABLE\n2\nLAYER\n70\n1\n"
        "0\nLAYER\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n0\nENDTAB\n0\nENDSEC\n";
    if (!blocks.empty()) {
        text += "0\nSECTION\n2\nBLOCKS\n" + blocks + "0\nENDSEC\n";
    }
    text += "0\nSECTION\n2\nENTITIES\n" + entities + "0\nENDSEC\n0\nEOF\n";
    return text;
}

std::string blockDef(const std::string& name, const std::string& entities) {
    return "0\nBLOCK\n8\n0\n2\n" + name + "\n70\n0\n10\n0\n20\n0\n30\n0\n3\n" +
           name + "\n1\n\n" + entities + "0\nENDBLK\n8\n0\n";
}

std::string insertEntity(const std::string& name) {
    return "0\nINSERT\n8\n0\n2\n" + name + "\n10\n0\n20\n0\n30\n0\n";
}

#ifdef DWGSUPPORT
class CaptureHatchDxf : public lc::test::NullDrwInterface {
public:
    std::vector<DRW_Line> lines;
    std::vector<DRW_Hatch> hatches;
    void addLine(const DRW_Line& line) override { lines.push_back(line); }
    void addHatch(const DRW_Hatch* hatch) override {
        if (hatch != nullptr) hatches.push_back(*hatch);
    }
};

class WriteCapturedDwg : public lc::test::NullDrwInterface {
public:
    dwgRW* writer = nullptr;
    CaptureHatchDxf* capture = nullptr;
    void writeLayers() override {
        DRW_Layer layer;
        layer.name = "0";
        REQUIRE(writer->addLayer(&layer));
    }
    void writeEntities() override {
        for (DRW_Line& line : capture->lines) REQUIRE(writer->writeLine(&line));
        for (DRW_Hatch& hatch : capture->hatches) REQUIRE(writer->writeHatch(&hatch));
    }
};

bool dxfToDwg(const std::filesystem::path& dxf, const std::filesystem::path& dwg) {
    CaptureHatchDxf capture;
    dxfRW reader(dxf.string().c_str());
    if (!reader.read(&capture, true)) return false;
    WriteCapturedDwg writerIface;
    dwgRW writer(dwg.string().c_str());
    writerIface.writer = &writer;
    writerIface.capture = &capture;
    return writer.write(&writerIface, DRW::AC1027, true);
}
#endif

} // namespace

TEST_CASE("A valid DXF hatch still imports", "[hatch][h2][import]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h2_valid_dxf");
    const auto file = out.file("valid.dxf");
    writeFile(file, dxfDocument(hatchEntity("0") + lineEntity(10, 0, 14, 0)));

    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_FilterDXFRW filter;
    REQUIRE(filter.fileImport(graphic, lc::test::toQString(file), RS2::FormatDXFRW));
    CHECK(filter.lastErrorCode() == 0);
    CHECK(countType(graphic, RS2::EntityHatch) == 1);
    CHECK(countType(graphic, RS2::EntityLine) == 1);
    RS_Hatch* hatch = firstHatch(graphic);
    REQUIRE(hatch);
    CHECK(hatch->getParent() == &graphic);
    CHECK(hatch->getUpdateError() == RS_Hatch::HATCH_OK);
}

TEST_CASE("A 5e-11 DXF hatch gap fails file status and keeps siblings",
          "[hatch][h2][import][gap]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h2_gap_dxf");
    const auto file = out.file("gap.dxf");
    writeFile(file, dxfDocument(lineEntity(0, 10, 4, 10) + hatchEntity("5e-11") +
                                lineEntity(10, 0, 14, 0)));

    UndoGraphic graphic;
    graphic.initForNewDocument();
    auto* existing = new RS_Line(&graphic, RS_Vector(-1, -1), RS_Vector(-2, -2));
    graphic.addEntity(existing);
    const int undoBefore = graphic.countUndoCycles();

    RS_FilterDXFRW filter;
    CHECK_FALSE(filter.fileImport(graphic, lc::test::toQString(file), RS2::FormatDXFRW));
    CHECK(filter.lastError().contains(QStringLiteral("hatch")));
    CHECK(filter.lastErrorCode() == DRW::BAD_READ_ENTITIES);
    CHECK(countType(graphic, RS2::EntityHatch) == 0);
    CHECK(countType(graphic, RS2::EntityLine) == 3);
    CHECK(graphic.countUndoCycles() == undoBefore);
}

TEST_CASE("An empty DXF hatch boundary fails file status",
          "[hatch][h2][import][stage]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h2_empty_dxf");
    const auto file = out.file("empty.dxf");
    writeFile(file, dxfDocument(emptyHatchEntity() + lineEntity(0, 0, 1, 0)));

    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_FilterDXFRW filter;
    CHECK_FALSE(filter.fileImport(graphic, lc::test::toQString(file), RS2::FormatDXFRW));
    CHECK(filter.lastError().contains(QStringLiteral("hatch")));
    CHECK(countType(graphic, RS2::EntityHatch) == 0);
    CHECK(countType(graphic, RS2::EntityLine) == 1);
}

TEST_CASE("An unsupported DXF hatch spline degree fails before attachment",
          "[hatch][h2][import][stage]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h2_unsupported_dxf");
    const auto file = out.file("unsupported.dxf");
    writeFile(file, dxfDocument(unsupportedSplineHatchEntity() + lineEntity(0, 0, 1, 0)));

    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_FilterDXFRW filter;
    CHECK_FALSE(filter.fileImport(graphic, lc::test::toQString(file), RS2::FormatDXFRW));
    CHECK(filter.lastError().contains(QStringLiteral("unsupported")));
    CHECK(countType(graphic, RS2::EntityHatch) == 0);
    CHECK(countType(graphic, RS2::EntityLine) == 1);
}

TEST_CASE("A spline-line hatch seam that snap no longer closes fails file status",
          "[hatch][h2][import][seam]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h2_seam_dxf");
    const auto closed = out.file("closed.dxf");
    const auto gapped = out.file("gapped.dxf");
    writeFile(closed, dxfDocument(splineLineSeamHatchEntity("0") + lineEntity(10, 0, 14, 0)));
    writeFile(gapped, dxfDocument(splineLineSeamHatchEntity("5e-11") + lineEntity(10, 0, 14, 0)));

    RS_Graphic closedGraphic;
    closedGraphic.initForNewDocument();
    RS_FilterDXFRW closedFilter;
    REQUIRE(closedFilter.fileImport(closedGraphic, lc::test::toQString(closed), RS2::FormatDXFRW));
    CHECK(countType(closedGraphic, RS2::EntityHatch) == 1);

    RS_Graphic gappedGraphic;
    gappedGraphic.initForNewDocument();
    RS_FilterDXFRW gappedFilter;
    CHECK_FALSE(gappedFilter.fileImport(gappedGraphic, lc::test::toQString(gapped), RS2::FormatDXFRW));
    CHECK(gappedFilter.lastError().contains(QStringLiteral("hatch")));
    CHECK(countType(gappedGraphic, RS2::EntityHatch) == 0);
    CHECK(countType(gappedGraphic, RS2::EntityLine) == 1);
}

TEST_CASE("A later valid DXF hatch still imports after a refused hatch",
          "[hatch][h2][import][sibling]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h2_later_dxf");
    const auto file = out.file("later.dxf");
    writeFile(file, dxfDocument(hatchEntity("0") + hatchEntity("5e-11") + hatchEntity("0")));

    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_FilterDXFRW filter;
    CHECK_FALSE(filter.fileImport(graphic, lc::test::toQString(file), RS2::FormatDXFRW));
    CHECK(countType(graphic, RS2::EntityHatch) == 2);
}

TEST_CASE("A refused hatch in a block fails file status and keeps the insert",
          "[hatch][h2][import][block]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h2_block_dxf");
    const auto file = out.file("block.dxf");
    writeFile(file, dxfDocument(insertEntity("HATCHBOX") + lineEntity(20, 0, 24, 0),
                                blockDef("HATCHBOX", hatchEntity("5e-11") +
                                                         lineEntity(0, 4, 4, 4))));

    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_FilterDXFRW filter;
    CHECK_FALSE(filter.fileImport(graphic, lc::test::toQString(file), RS2::FormatDXFRW));
    CHECK(countType(graphic, RS2::EntityInsert) == 1);
    CHECK(countType(graphic, RS2::EntityLine) == 1);
    RS_Block* block = graphic.findBlock(QStringLiteral("HATCHBOX"));
    REQUIRE(block);
    CHECK(countType(*block, RS2::EntityHatch) == 0);
    CHECK(countType(*block, RS2::EntityLine) == 1);
}

TEST_CASE("A refused hatch in a nested block fails file status",
          "[hatch][h2][import][nested]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h2_nested_dxf");
    const auto file = out.file("nested.dxf");
    writeFile(file, dxfDocument(insertEntity("OUTER"),
                                blockDef("INNER", hatchEntity("5e-11")) +
                                    blockDef("OUTER", insertEntity("INNER") +
                                                          lineEntity(0, 5, 2, 5))));

    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_FilterDXFRW filter;
    CHECK_FALSE(filter.fileImport(graphic, lc::test::toQString(file), RS2::FormatDXFRW));
    RS_Block* inner = graphic.findBlock(QStringLiteral("INNER"));
    RS_Block* outer = graphic.findBlock(QStringLiteral("OUTER"));
    REQUIRE(inner);
    REQUIRE(outer);
    CHECK(countType(*inner, RS2::EntityHatch) == 0);
    CHECK(countType(*outer, RS2::EntityInsert) == 1);
    CHECK(countType(*outer, RS2::EntityLine) == 1);
}

TEST_CASE("FileIO reports a partial hatch import through the error callback",
          "[hatch][h2][import][callback]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h2_callback_dxf");
    const auto file = out.file("callback.dxf");
    writeFile(file, dxfDocument(hatchEntity("5e-11") + lineEntity(0, 0, 1, 0)));

    RS_Graphic graphic;
    graphic.initForNewDocument();
    int callbacks = 0;
    bool partial = false;
    QString message;
    CHECK_FALSE(RS_FileIO::instance()->fileImport(
        graphic, lc::test::toQString(file), RS2::FormatDXFRW,
        [&](bool isPartial, const QString& error) {
            ++callbacks;
            partial = isPartial;
            message = error;
            return false;
        }));
    CHECK(callbacks == 1);
    CHECK(partial);
    CHECK(message.contains(QStringLiteral("hatch")));
    CHECK(countType(graphic, RS2::EntityLine) == 1);
    CHECK(countType(graphic, RS2::EntityHatch) == 0);
}

#ifdef DWGSUPPORT
TEST_CASE("A valid DWG hatch still imports", "[hatch][h2][import][dwg]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h2_valid_dwg");
    const auto dxf = out.file("valid.dxf");
    const auto dwg = out.file("valid.dwg");
    writeFile(dxf, dxfDocument(hatchEntity("0") + lineEntity(10, 0, 14, 0)));
    REQUIRE(dxfToDwg(dxf, dwg));

    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_FilterDXFRW filter;
    REQUIRE(filter.fileImport(graphic, lc::test::toQString(dwg), RS2::FormatDWG));
    CHECK(countType(graphic, RS2::EntityHatch) == 1);
    CHECK(countType(graphic, RS2::EntityLine) == 1);
}

TEST_CASE("A 5e-11 DWG hatch gap fails file status and keeps siblings",
          "[hatch][h2][import][dwg][gap]") {
    REQUIRE(lc::test::ensureSettings());
    lc::test::QuietLog quiet;
    lc::test::OutputDirectory out("h2_gap_dwg");
    const auto dxf = out.file("gap.dxf");
    const auto dwg = out.file("gap.dwg");
    writeFile(dxf, dxfDocument(lineEntity(0, 10, 4, 10) + hatchEntity("5e-11") +
                               lineEntity(10, 0, 14, 0)));
    REQUIRE(dxfToDwg(dxf, dwg));

    RS_Graphic graphic;
    graphic.initForNewDocument();
    RS_FilterDXFRW filter;
    CHECK_FALSE(filter.fileImport(graphic, lc::test::toQString(dwg), RS2::FormatDWG));
    CHECK(filter.lastError().contains(QStringLiteral("hatch")));
    CHECK(filter.lastErrorCode() == DRW::BAD_READ_ENTITIES);
    CHECK(countType(graphic, RS2::EntityHatch) == 0);
    CHECK(countType(graphic, RS2::EntityLine) == 2);
}
#endif
