/*
 * ********************************************************************************
 * This file is part of the LibreCAD project, a 2D CAD program
 *
 * Copyright (C) 2026 LibreCAD.org
 * Copyright (C) 2026 Dongxu Li (github.com/dxli)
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
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301,
 * USA.
 * ********************************************************************************
 */

// Issue #2297: the Style Sheet of Widget Options is a checkbox beside its path,
// so it can be switched off without losing the path. The path of a file that is
// not there (a drive that is not mounted) used to be dropped when the dialog
// opened, and OK then saved an empty one.

#include <catch2/catch_test_macros.hpp>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTemporaryFile>

#include "lc_actiontestsupport.h"
#include "lc_customstylehelper.h"
#include "lc_settingguard.h"
#include "lc_widgetoptionsdialog.h"
#include "qc_applicationwindow.h"
#include "rs_settings.h"
#include "rs_system.h"

namespace {

using lc::test::SettingGuard;

const QString kSheet = QStringLiteral("QLabel { color: red; }");

// A style sheet in the application is process-wide, and loadFromSettings() leaves
// the Widgets group open: put both back.
struct SheetReset {
    ~SheetReset() {
        qApp->setStyleSheet({});
        RS_SETTINGS->endGroup();
    }
};

// The settings of a version from before the checkbox existed have no such key.
void forgetAllowStyleSheet() {
    const auto group = RS_SETTINGS->beginGroupGuard("Widgets");
    RS_SETTINGS->remove("AllowStyleSheet");
}

struct SheetFile {
    SheetFile() {
        REQUIRE(file.open());
        file.write(kSheet.toUtf8());
        file.close();
    }
    QString path() const { return file.fileName(); }
    QTemporaryFile file;
};

// Opens Widget Options and checks what it shows of the style sheet.
void checkShown(const QString& path, const bool ticked) {
    LC_WidgetOptionsDialog dialog;
    const auto* field = dialog.findChild<QLineEdit*>("stylesheet_field");
    const auto* box = dialog.findChild<QCheckBox*>("stylesheet_checkbox");
    REQUIRE(field != nullptr);
    REQUIRE(box != nullptr);
    CHECK(field->text().toStdString() == path.toStdString());
    CHECK(box->isChecked() == ticked);
}

} // namespace

TEST_CASE("Widget Options shows the saved style sheet and whether it is on", "[gui][dialog][stylesheet][issue2297]") {
    REQUIRE(lc::test::application() != nullptr);
    const SettingGuard path{RS_SETTINGS, "Widgets", "StyleSheet"};
    const SettingGuard allow{RS_SETTINGS, "Widgets", "AllowStyleSheet"};
    const QString missing = QStringLiteral("/no/such/dir/lc-style.qss");

    SECTION("a path whose file is missing is kept") {
        path.set(missing);
        allow.set(true);
        checkShown(missing, true);
    }
    SECTION("a path that is switched off is kept, unticked") {
        path.set(missing);
        allow.set(false);
        checkShown(missing, false);
    }
    SECTION("a path saved before the checkbox existed is on") {
        path.set(missing);
        forgetAllowStyleSheet();
        checkShown(missing, true);
    }
    SECTION("nothing saved is on, so a path typed in is applied as before") {
        path.set(QString{});
        forgetAllowStyleSheet();
        checkShown(QString{}, true);
    }
}

TEST_CASE("Start-up applies the style sheet only when it is on", "[gui][stylesheet][issue2297]") {
    REQUIRE(lc::test::application() != nullptr);
    const SettingGuard path{RS_SETTINGS, "Widgets", "StyleSheet"};
    const SettingGuard allow{RS_SETTINGS, "Widgets", "AllowStyleSheet"};
    const SheetReset reset;
    const SheetFile sheet;
    path.set(sheet.path());
    LC_CustomStyleHelper helper{nullptr};

    SECTION("switched off") {
        allow.set(false);
        helper.loadFromSettings();
        CHECK(qApp->styleSheet().isEmpty());
    }
    SECTION("switched on") {
        allow.set(true);
        helper.loadFromSettings();
        CHECK(qApp->styleSheet().toStdString() == kSheet.toStdString());
    }
    SECTION("saved before the checkbox existed") {
        forgetAllowStyleSheet();
        helper.loadFromSettings();
        CHECK(qApp->styleSheet().toStdString() == kSheet.toStdString());
    }
}

// Run in a child process because the real RS_System and application window are
// process-wide singletons. The fake AppImage paths live entirely in a temp dir.
TEST_CASE("Bundled stylesheet selection preserves custom settings", "[gui][dialog][stylesheet][bundled]") {
    constexpr auto fixtureKey = "LC_TEST_BUNDLED_STYLE_FIXTURE";
    const QString fixtureRoot = qEnvironmentVariable(fixtureKey);
    if (!fixtureRoot.isEmpty()) {
        // Redirect before application() initializes the process-wide RS_Settings.
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                           fixtureRoot + QStringLiteral("/settings/user"));
        QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope,
                           fixtureRoot + QStringLiteral("/settings/system"));
    }
    REQUIRE(lc::test::application() != nullptr);
    if (fixtureRoot.isEmpty()) {
        QTemporaryDir fixture;
        REQUIRE(fixture.isValid());
        QProcess child;
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert(QLatin1String(fixtureKey), fixture.path());
        env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        child.setProcessEnvironment(env);
        child.start(QCoreApplication::applicationFilePath(),
                    {QStringLiteral("Bundled stylesheet selection preserves custom settings"),
                     QStringLiteral("--reporter"), QStringLiteral("compact")});
        REQUIRE(child.waitForStarted(10000));
        REQUIRE(child.waitForFinished(55000));
        INFO(child.readAllStandardOutput().toStdString());
        INFO(child.readAllStandardError().toStdString());
        REQUIRE(child.exitStatus() == QProcess::NormalExit);
        REQUIRE(child.exitCode() == 0);
        return;
    }

    const QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                             QStringLiteral("LibreCAD"), QStringLiteral("LibreCAD-tests"));
    REQUIRE(settings.fileName().startsWith(fixtureRoot + QStringLiteral("/settings/user/")));
    const QString mount = fixtureRoot + QStringLiteral("/.mount-style-fixture");
    const QString share = mount + QStringLiteral("/share/lc-style-fixture");
    REQUIRE(QDir().mkpath(share + QStringLiteral("/stylesheets")));
    REQUIRE(QDir().mkpath(share + QStringLiteral("/styling")));
    REQUIRE(QDir().mkpath(fixtureRoot + QStringLiteral("/cwd")));
    const QString bundledPath = share + QStringLiteral("/stylesheets/dark.qss");
    const QString shadowPath = fixtureRoot + QStringLiteral("/cwd/dark.qss");
    const QString customPath = fixtureRoot + QStringLiteral("/cwd/custom.qss");
    const QByteArray bundledSheet("QWidget { color: #eeeeee; background-color: #222222; }");
    const QByteArray shadowSheet("QWidget { color: #123456; }");
    const QByteArray customSheet("QWidget { color: #654321; }");
    const auto writeFile = [](const QString& name, const QByteArray& data) {
        QFile file(name);
        return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
    };
    REQUIRE(writeFile(bundledPath, bundledSheet));
    REQUIRE(writeFile(shadowPath, shadowSheet));
    REQUIRE(writeFile(customPath, customSheet));
    REQUIRE(QFile::copy(QStringLiteral(LIBRECAD_SOURCE_DIR "/librecad/support/styling/Dark.lcis"),
                        share + QStringLiteral("/styling/Dark.lcis")));
    REQUIRE(QDir::setCurrent(fixtureRoot + QStringLiteral("/cwd")));
    RS_SYSTEM->init(QStringLiteral("LibreCAD"), QStringLiteral("tests"),
                    QStringLiteral("lc-style-fixture"), mount + QStringLiteral("/app"));
    REQUIRE(RS_SYSTEM->getDirectoryList(QStringLiteral("stylesheets")).contains(
        share + QStringLiteral("/stylesheets")));

    // Construction initializes the singleton before settings for this scenario.
    REQUIRE(QC_ApplicationWindow::getAppWindow() != nullptr);
    RS_SETTINGS->writeSingle(QStringLiteral("UiIconsStyling"), QStringLiteral("IconOverridesDir"), QString{});
    RS_SETTINGS->writeSingle(QStringLiteral("Widgets"), QStringLiteral("StyleSheet"), customPath);
    RS_SETTINGS->writeSingle(QStringLiteral("Widgets"), QStringLiteral("AllowStyleSheet"), true);

    {
        LC_WidgetOptionsDialog dialog;
        auto* combo = dialog.findChild<QComboBox*>("bundledThemeCombo");
        auto* field = dialog.findChild<QLineEdit*>("stylesheet_field");
        auto* enabled = dialog.findChild<QCheckBox*>("stylesheet_checkbox");
        auto* icons = dialog.findChild<QComboBox*>("cbIconsStyle");
        auto* iconMain = dialog.findChild<QComboBox*>("cbIconColorMain");
        auto* saveIcon = dialog.findChild<QPushButton*>("pbStyleSave");
        auto* removeIcon = dialog.findChild<QPushButton*>("pbRemoveStyle");
        REQUIRE(combo != nullptr); REQUIRE(field != nullptr); REQUIRE(enabled != nullptr);
        REQUIRE(icons != nullptr); REQUIRE(iconMain != nullptr);
        REQUIRE(saveIcon != nullptr); REQUIRE(removeIcon != nullptr);
        const int dark = combo->findText(QStringLiteral("dark"));
        const int darkIcons = icons->findText(QStringLiteral("Dark"));
        REQUIRE(dark >= 2); REQUIRE(darkIcons >= 0);
        CHECK(combo->currentIndex() == 1);
        CHECK(field->text() == QDir::toNativeSeparators(customPath));
        CHECK(icons->isEnabled());
        CHECK_FALSE(saveIcon->isEnabled());
        CHECK_FALSE(removeIcon->isEnabled());
        const QString previousIconColor = iconMain->currentText();
        combo->setCurrentIndex(dark);
        CHECK(enabled->isChecked());
        CHECK(field->text() == QDir::toNativeSeparators(bundledPath));
        CHECK(iconMain->currentText() == previousIconColor);
        combo->setCurrentIndex(1);
        CHECK(field->text() == QDir::toNativeSeparators(customPath));
        combo->setCurrentIndex(dark);
        dialog.accept();
        CHECK(RS_SETTINGS->readStrSingle(QStringLiteral("Widgets"), QStringLiteral("StyleSheet"), {}) == QStringLiteral("bundled:dark"));
        CHECK(qApp->styleSheet() == QString::fromLatin1(bundledSheet));
    }
    {
        LC_WidgetOptionsDialog dialog;
        auto* combo = dialog.findChild<QComboBox*>("bundledThemeCombo");
        auto* field = dialog.findChild<QLineEdit*>("stylesheet_field");
        auto* enabled = dialog.findChild<QCheckBox*>("stylesheet_checkbox");
        auto* icons = dialog.findChild<QComboBox*>("cbIconsStyle");
        auto* iconMain = dialog.findChild<QComboBox*>("cbIconColorMain");
        REQUIRE(combo != nullptr); REQUIRE(field != nullptr); REQUIRE(enabled != nullptr);
        REQUIRE(icons != nullptr); REQUIRE(iconMain != nullptr);
        CHECK(combo->currentText() == QStringLiteral("dark"));
        CHECK(field->text() == QDir::toNativeSeparators(bundledPath));
        const int darkIcons = icons->findText(QStringLiteral("Dark"));
        REQUIRE(darkIcons >= 0);
        icons->setCurrentIndex(darkIcons);
        CHECK(iconMain->currentText().compare(QStringLiteral("#cccccc"), Qt::CaseInsensitive) == 0);
        combo->setCurrentIndex(0);
        CHECK_FALSE(enabled->isChecked());
        CHECK(field->text() == QDir::toNativeSeparators(bundledPath));
        dialog.accept();
        CHECK_FALSE(RS_SETTINGS->readBoolSingle(QStringLiteral("Widgets"), QStringLiteral("AllowStyleSheet"), true));
        CHECK(RS_SETTINGS->readStrSingle(QStringLiteral("Widgets"), QStringLiteral("StyleSheet"), {}) == QStringLiteral("bundled:dark"));
        CHECK(qApp->styleSheet().isEmpty());
    }
    {
        RS_SETTINGS->writeSingle(QStringLiteral("Widgets"), QStringLiteral("StyleSheet"), QStringLiteral("dark.qss"));
        RS_SETTINGS->writeSingle(QStringLiteral("Widgets"), QStringLiteral("AllowStyleSheet"), true);
        LC_WidgetOptionsDialog dialog;
        auto* combo = dialog.findChild<QComboBox*>("bundledThemeCombo");
        auto* field = dialog.findChild<QLineEdit*>("stylesheet_field");
        REQUIRE(combo != nullptr); REQUIRE(field != nullptr);
        CHECK(combo->currentIndex() == 1);
        CHECK(field->text() == QStringLiteral("dark.qss"));
        LC_CustomStyleHelper helper(nullptr);
        REQUIRE(helper.loadStyleSheet(QStringLiteral("dark.qss")));
        CHECK(qApp->styleSheet() == QString::fromLatin1(shadowSheet));
    }
    {
        REQUIRE(QFile::remove(shadowPath));
        RS_SETTINGS->writeSingle(QStringLiteral("Widgets"), QStringLiteral("StyleSheet"), QStringLiteral("dark.qss"));
        LC_WidgetOptionsDialog dialog;
        auto* combo = dialog.findChild<QComboBox*>("bundledThemeCombo");
        auto* field = dialog.findChild<QLineEdit*>("stylesheet_field");
        REQUIRE(combo != nullptr); REQUIRE(field != nullptr);
        CHECK(combo->currentText() == QStringLiteral("dark"));
        CHECK(field->text() == QDir::toNativeSeparators(bundledPath));
        dialog.accept();
        CHECK(RS_SETTINGS->readStrSingle(QStringLiteral("Widgets"), QStringLiteral("StyleSheet"), {}) == QStringLiteral("bundled:dark"));
    }
}
