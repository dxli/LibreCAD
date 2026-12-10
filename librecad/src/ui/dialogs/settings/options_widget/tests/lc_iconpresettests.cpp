/*
 * Copyright (C) 2026 LibreCAD.org
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include <catch2/catch_test_macros.hpp>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>

#include "lc_actiontestsupport.h"
#include "lc_iconcolorsoptions.h"
#include "rs_system.h"

namespace {
constexpr auto kFixtureKey = "LC_TEST_BUNDLED_ICON_PRESETS_FIXTURE";
const QString kTestName = QStringLiteral("Bundled icon presets preserve custom styles");

bool writeStyle(const QString& path, const QString& name, const QString& color) {
    const QJsonObject setting{{"colorSvgString", color}, {"colorType", "main"},
                              {"iconMode", "any"}, {"iconState", "any"}};
    const QJsonObject style{{"type", "LibreCAD Icons Style"}, {"name", name},
                            {"settings", QJsonArray{setting}}};
    QFile file(path);
    const QByteArray data = QJsonDocument(style).toJson();
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}

QString mainColor(const LC_IconColorsOptions& options) {
    return options.getColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState,
                            LC_SVGIconEngineAPI::Main);
}
}

TEST_CASE("Bundled icon presets preserve custom styles", "[gui][icons][bundled]") {
    REQUIRE(lc::test::application() != nullptr);
    const QString fixtureRoot = qEnvironmentVariable(kFixtureKey);
    if (fixtureRoot.isEmpty()) {
        QTemporaryDir fixture;
        REQUIRE(fixture.isValid());
        QProcess child;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert(QLatin1String(kFixtureKey), fixture.path());
        env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        child.setProcessEnvironment(env);
        child.start(QCoreApplication::applicationFilePath(),
                    {kTestName, QStringLiteral("--reporter"), QStringLiteral("compact")});
        REQUIRE(child.waitForStarted(10000));
        REQUIRE(child.waitForFinished(55000));
        INFO(child.readAllStandardOutput().toStdString());
        INFO(child.readAllStandardError().toStdString());
        REQUIRE(child.exitStatus() == QProcess::NormalExit);
        REQUIRE(child.exitCode() == 0);
        return;
    }

    // Keep the process-wide RS_System singleton and current directory isolated.
    const QString appDirName = QStringLiteral("lc-icon-fixture-") + QFileInfo(fixtureRoot).fileName();
    const QString mount = fixtureRoot + QStringLiteral("/.mount-icon-fixture");
    const QString bundled = mount + QStringLiteral("/share/") + appDirName + QStringLiteral("/styling");
    const QString custom = fixtureRoot + QStringLiteral("/custom");
    const QString cwd = fixtureRoot + QStringLiteral("/cwd");
    REQUIRE(QDir().mkpath(bundled));
    REQUIRE(QDir().mkpath(custom));
    REQUIRE(QDir().mkpath(cwd));
    const QString shipped = bundled + QStringLiteral("/Dark.lcis");
    REQUIRE(QFile::copy(QStringLiteral(LIBRECAD_SOURCE_DIR "/librecad/support/styling/Dark.lcis"), shipped));
    REQUIRE(writeStyle(cwd + QStringLiteral("/Rogue.lcis"), QStringLiteral("Rogue"), QStringLiteral("#123456")));
    REQUIRE(QDir::setCurrent(cwd));
    RS_SYSTEM->init(QStringLiteral("LibreCAD"), QStringLiteral("tests"), appDirName,
                    mount + QStringLiteral("/app"));
    REQUIRE(RS_SYSTEM->getDirectoryList(QStringLiteral("styling")).contains(bundled));

    LC_IconColorsOptions options;
    options.setColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState,
                     LC_SVGIconEngineAPI::Main, QStringLiteral("#654321"));
    options.mark();
    QStringList names;
    options.getAvailableStyles(names);
    CHECK(names.contains(QStringLiteral("Dark")));
    CHECK_FALSE(names.contains(QStringLiteral("Rogue")));
    CHECK(mainColor(options) == QStringLiteral("#654321")); // discovery is not application
    CHECK_FALSE(options.canModifyUserStyles());
    CHECK_FALSE(options.removeStyle(QStringLiteral("Dark")));
    CHECK_FALSE(options.saveToFile(QStringLiteral("Dark")));
    REQUIRE(options.loadFromFile(QStringLiteral("Dark")));
    CHECK(mainColor(options) == QStringLiteral("#cccccc"));
    options.restore();
    CHECK(mainColor(options) == QStringLiteral("#654321"));
    CHECK(QFile::exists(shipped));

    // A broken custom preset cannot overwrite the currently selected colors.
    const QString invalidFile = custom + QStringLiteral("/Invalid.lcis");
    REQUIRE(writeStyle(invalidFile, QStringLiteral("Dark"), QString()));
    options.setIconsOverridesDir(custom);
    CHECK_FALSE(options.loadFromFile(QStringLiteral("Dark")));
    CHECK(mainColor(options) == QStringLiteral("#654321"));
    REQUIRE(QFile::remove(invalidFile));

    // A custom preset with the same display name wins, even if its file name differs.
    const QString customFile = custom + QStringLiteral("/Renamed.lcis");
    REQUIRE(writeStyle(customFile, QStringLiteral("Dark"), QStringLiteral("#112233")));
    options.setIconsOverridesDir(custom);
    REQUIRE(options.canModifyUserStyles());
    names.clear();
    options.getAvailableStyles(names);
    CHECK(names.count(QStringLiteral("Dark")) == 1);
    REQUIRE(options.loadFromFile(QStringLiteral("Dark")));
    CHECK(mainColor(options) == QStringLiteral("#112233"));
    QStringList userStyles;
    options.getUserStyles(userStyles);
    CHECK(userStyles.contains(QStringLiteral("Dark")));
    options.setColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState,
                     LC_SVGIconEngineAPI::Main, QStringLiteral("#445566"));
    REQUIRE(options.saveToFile(QStringLiteral("Dark")));
    CHECK_FALSE(QFile::exists(custom + QStringLiteral("/Dark.lcis")));
    REQUIRE(options.loadFromFile(QStringLiteral("Dark")));
    CHECK(mainColor(options) == QStringLiteral("#445566"));
    REQUIRE(options.removeStyle(QStringLiteral("Dark")));
    CHECK_FALSE(QFile::exists(customFile));
    CHECK(QFile::exists(shipped));
    REQUIRE(options.loadFromFile(QStringLiteral("Dark")));
    CHECK(mainColor(options) == QStringLiteral("#cccccc"));
    CHECK_FALSE(options.loadFromFile(QStringLiteral("Missing")));
    CHECK(mainColor(options) == QStringLiteral("#cccccc"));
    REQUIRE(options.saveToFile(QStringLiteral("My style")));
    const QString savedFile = custom + QStringLiteral("/Mystyle.lcis");
    QFile saved(savedFile);
    REQUIRE(saved.open(QIODevice::ReadOnly));
    const QByteArray savedContents = saved.readAll();
    saved.close();
    CHECK_FALSE(options.saveToFile(QStringLiteral("Mystyle")));
    REQUIRE(saved.open(QIODevice::ReadOnly));
    CHECK(saved.readAll() == savedContents);
    saved.close();
    CHECK_FALSE(options.saveToFile(QStringLiteral("!!!")));
    const QString otherFile = custom + QStringLiteral("/Other.lcis");
    QFile other(otherFile);
    REQUIRE(other.open(QIODevice::WriteOnly));
    REQUIRE(other.write("not a preset") == 12);
    other.close();
    CHECK_FALSE(options.saveToFile(QStringLiteral("Other")));
    REQUIRE(other.open(QIODevice::ReadOnly));
    CHECK(other.readAll() == QByteArray("not a preset"));
    other.close();
    userStyles.clear();
    options.getUserStyles(userStyles);
    CHECK(userStyles.contains(QStringLiteral("My style")));
    CHECK(options.removeStyle(QStringLiteral("My style")));

    // An explicitly configured directory remains user-owned even if also discovered.
    options.setIconsOverridesDir(bundled);
    REQUIRE(options.canModifyUserStyles());
    REQUIRE(options.removeStyle(QStringLiteral("Dark")));
    CHECK_FALSE(QFile::exists(shipped));
}
