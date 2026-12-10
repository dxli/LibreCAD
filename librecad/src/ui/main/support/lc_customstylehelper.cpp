/*******************************************************************************
 *
 This file is part of the LibreCAD project, a 2D CAD program

 Copyright (C) 2025 LibreCAD.org
 Copyright (C) 2025 sand1024

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 ******************************************************************************/
#include "lc_customstylehelper.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStyleFactory>

#include "rs_settings.h"
#include "rs_system.h"

#ifdef Q_OS_WIN
#include "qc_applicationwindow.h"

#include <windows.h>
#include <dwmapi.h>
#endif

void LC_CustomStyleHelper::loadFromSettings() {
    LC_GROUP("Widgets");
    {
        const bool allowStyle = LC_GET_BOOL("AllowStyle", false);
        if (allowStyle) {
            const QString style = LC_GET_STR("Style", "");
            QApplication::setStyle(QStyleFactory::create(style));
        }

        const QString sheet_path = LC_GET_STR("StyleSheet", "");
        if (LC_GET_BOOL("AllowStyleSheet", true)) {
            if (loadStyleSheet(sheet_path)) {
                m_styleSheetPath = sheet_path;
            }
        }
#ifdef Q_OS_WIN
        else {
            updateTitleBarTheme(true);
        }
#endif
    }
}

bool LC_CustomStyleHelper::loadStyleSheet(const QString& path) {
    constexpr auto bundledPrefix = "bundled:";
    QString resolvedPath = path;
    if (path.startsWith(QLatin1String(bundledPrefix))) {
        resolvedPath = resolveBundledPath(path.mid(int(sizeof("bundled:") - 1)));
    } else if (!path.isEmpty() && !QFile::exists(path)
               && QFileInfo(path).fileName() == path) {
        // Preserve the short-name fallback used by earlier bundled selections.
        resolvedPath = resolveBundledPath(path);
    }
    bool isDark = false;
    if (!resolvedPath.isEmpty() && QFile::exists(resolvedPath)) {
        QFile file(resolvedPath);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QByteArray contents = file.readAll();
            qApp->setStyleSheet(QString::fromLatin1(contents));
            m_styleSheetPath = path;
            isDark = detectDarkStyleSheet(contents);
            updateTitleBarTheme(isDark);
            return true;
        }
    }
    else {
        qApp->setStyleSheet("");
        m_styleSheetPath = path;
#ifdef Q_OS_WIN
        updateTitleBarTheme(true);
#else
        updateTitleBarTheme(false);
#endif
    }
    return false;
}

QStringList LC_CustomStyleHelper::getBundledStyleSheets() const {
    QStringList result;
    const QStringList dirs = RS_System::instance()->getDirectoryList("stylesheets");
    for (const auto& dir : dirs) {
        const QDir d(dir);
        if (d.exists()) {
            const auto entries = d.entryList({"*.qss"}, QDir::Files, QDir::Name);
            for (const auto& entry : entries) {
                const QString name = QFileInfo(entry).completeBaseName();
                if (!result.contains(name)) {
                    result.append(name);
                }
            }
        }
    }
    return result;
}

QString LC_CustomStyleHelper::resolveBundledPath(const QString& name) const {
    if (name.isEmpty() || name == "." || name == ".." || QFileInfo(name).fileName() != name) {
        return {};
    }
    const QString fileName = name.endsWith(".qss", Qt::CaseInsensitive) ? name : name + ".qss";
    const QStringList dirs = RS_System::instance()->getDirectoryList("stylesheets");
    for (const auto& dir : dirs) {
        const QFileInfo file(QDir(dir).filePath(fileName));
        if (file.isFile()) {
            return file.absoluteFilePath();
        }
    }
    return {};
}

void LC_CustomStyleHelper::reloadStyleSheet() {
    loadStyleSheet(m_styleSheetPath);
}

bool LC_CustomStyleHelper::detectDarkStyleSheet(const QByteArray& contents) {
    QRegularExpression rx(R"(QWidget\s*\{[^}]*background-color\s*:\s*([^;]+))");
    auto match = rx.match(QString::fromLatin1(contents));
    if (match.hasMatch()) {
        QColor bg(match.captured(1).trimmed());
        if (bg.isValid()) {
            return bg.lightnessF() < 0.4;
        }
    }
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

void LC_CustomStyleHelper::updateTitleBarTheme([[maybe_unused]] bool dark) const {
#ifdef Q_OS_WIN
    if (m_appWin) {
        const BOOL useDark = dark ? TRUE : FALSE;
        const HWND window = reinterpret_cast<HWND>(m_appWin->winId());
        // TRUE follows the Windows color mode; FALSE always uses light mode.
        // Windows 10 used attribute 19 before the public attribute 20.
        if (FAILED(DwmSetWindowAttribute(window, 20, &useDark, sizeof(useDark)))) {
            DwmSetWindowAttribute(window, 19, &useDark, sizeof(useDark));
        }
    }
#endif
}
