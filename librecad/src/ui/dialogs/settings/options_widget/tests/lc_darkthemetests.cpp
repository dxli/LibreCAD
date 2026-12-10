/*
 * This file is part of the LibreCAD project, a 2D CAD program.
 * Copyright (C) 2026 LibreCAD.org
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 */

#include <catch2/catch_test_macros.hpp>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRadioButton>
#include <QStyleOption>

#include "lc_actiontestsupport.h"

namespace {
// The theme's indicators and arrow are light on a dark or blue background.
// Count their rendered pixels inside the actual style-provided control rect,
// excluding the label so that it cannot mask a missing indicator.
int lightPixels(const QPixmap& pixmap, const QRect& logicalRect) {
    const QImage image = pixmap.toImage();
    const qreal scale = pixmap.devicePixelRatio();
    const QRect area(qRound(logicalRect.x() * scale), qRound(logicalRect.y() * scale),
                     qRound(logicalRect.width() * scale), qRound(logicalRect.height() * scale));
    const QRect clipped = area.intersected(image.rect());
    int count = 0;
    for (int y = clipped.top(); y <= clipped.bottom(); ++y) {
        for (int x = clipped.left(); x <= clipped.right(); ++x) {
            const QColor color = image.pixelColor(x, y);
            if (color.red() > 200 && color.green() > 200 && color.blue() > 200) {
                ++count;
            }
        }
    }
    return count;
}
} // namespace

// Run in a separate process: setting QApplication's style and stylesheet is
// global state, and this test must not change the appearance of other tests.
TEST_CASE("Dark theme renders recognizable control indicators", "[gui][stylesheet][bundled]") {
    REQUIRE(lc::test::application() != nullptr);
    constexpr auto childKey = "LC_TEST_DARK_INDICATORS";
    if (!qEnvironmentVariableIsSet(childKey)) {
        QProcess child;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert(QLatin1String(childKey), QStringLiteral("1"));
        env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        env.insert(QStringLiteral("QT_SCALE_FACTOR"), QStringLiteral("1"));
        child.setProcessEnvironment(env);
        child.start(QCoreApplication::applicationFilePath(),
                    {QStringLiteral("Dark theme renders recognizable control indicators"),
                     QStringLiteral("--reporter"), QStringLiteral("compact")});
        REQUIRE(child.waitForStarted(10000));
        REQUIRE(child.waitForFinished(55000));
        INFO(child.readAllStandardOutput().toStdString());
        INFO(child.readAllStandardError().toStdString());
        REQUIRE(child.exitStatus() == QProcess::NormalExit);
        REQUIRE(child.exitCode() == 0);
        return;
    }

    QApplication::setStyle(QStringLiteral("Fusion"));
    QFile sheet(QStringLiteral(LIBRECAD_SOURCE_DIR "/librecad/support/stylesheets/dark.qss"));
    REQUIRE(sheet.open(QIODevice::ReadOnly));
    qApp->setStyleSheet(QString::fromUtf8(sheet.readAll()));

    for (const auto state : {Qt::Unchecked, Qt::PartiallyChecked, Qt::Checked}) {
        QCheckBox box(QStringLiteral("Label"));
        box.setTristate(state == Qt::PartiallyChecked);
        box.setCheckState(state);
        box.resize(150, 32);
        box.show();
        QApplication::processEvents();
        QStyleOptionButton option;
        option.initFrom(&box);
        option.rect = box.rect();
        const QRect rect = box.style()->subElementRect(QStyle::SE_CheckBoxIndicator, &option, &box);
        REQUIRE(rect.isValid());
        const int pixels = lightPixels(box.grab(), rect);
        INFO("checkbox state " << static_cast<int>(state) << ", light pixels " << pixels);
        if (state == Qt::Unchecked) {
            CHECK(pixels == 0);
        } else {
            CHECK(pixels >= 3);
        }
    }

    for (const bool checked : {false, true}) {
        QRadioButton button(QStringLiteral("Label"));
        button.setChecked(checked);
        button.resize(150, 32);
        button.show();
        QApplication::processEvents();
        QStyleOptionButton option;
        option.initFrom(&button);
        option.rect = button.rect();
        const QRect rect = button.style()->subElementRect(QStyle::SE_RadioButtonIndicator, &option, &button);
        REQUIRE(rect.isValid());
        const int pixels = lightPixels(button.grab(), rect);
        INFO("radio checked " << checked << ", light pixels " << pixels);
        CHECK((checked ? pixels >= 3 : pixels == 0));
    }

    QComboBox combo;
    combo.addItems({QStringLiteral("Label"), QStringLiteral("Other")});
    combo.resize(180, 32);
    combo.show();
    QApplication::processEvents();
    QStyleOptionComboBox option;
    option.initFrom(&combo);
    option.rect = combo.rect();
    option.frame = true;
    const QRect rect = combo.style()->subControlRect(QStyle::CC_ComboBox, &option,
                                                      QStyle::SC_ComboBoxArrow, &combo);
    REQUIRE(rect.isValid());
    CHECK(lightPixels(combo.grab(), rect) >= 3);
}
