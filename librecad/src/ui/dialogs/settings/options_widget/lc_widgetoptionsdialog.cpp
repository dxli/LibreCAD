/*
**********************************************************************************
**
** This file was created for the LibreCAD project (librecad.org), a 2D CAD program.
**
** Copyright (C) 2015 ravas (github.com/r-a-v-a-s)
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
**********************************************************************************
 */

#include "lc_widgetoptionsdialog.h"

#include <QColorDialog>
#include <QComboBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPixmapCache>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QStyleFactory>

#include "lc_dlgiconssetup.h"
#include "lc_inputtextdialog.h"
#include "lc_widgetfactory.h"
#include "lc_customstylehelper.h"
#include "qc_applicationwindow.h"
#include "rs_settings.h"

LC_WidgetOptionsDialog::LC_WidgetOptionsDialog(QWidget* parent)
    : LC_Dialog(parent, "WidgetOptions"){
    setupUi(this);
    connect(stylesheet_button, &QToolButton::clicked, this, &LC_WidgetOptionsDialog::chooseStyleSheet);

    const LC_CustomStyleHelper styleHelper(nullptr);
    const QStringList bundled = styleHelper.getBundledStyleSheets();
    auto* stylingLayout = qobject_cast<QGridLayout*>(
        stylesheet_checkbox->parentWidget()->layout());
    if (!bundled.isEmpty() && stylingLayout) {
        auto* bundledLabel = new QLabel(tr("Bundled Theme"), this);
        m_bundledThemeCombo = new QComboBox(this);
        m_bundledThemeCombo->setObjectName("bundledThemeCombo");
        bundledLabel->setBuddy(m_bundledThemeCombo);
        m_bundledThemeCombo->addItem(tr("(none)"));
        m_bundledThemeCombo->addItem(tr("(custom)"));
        for (const QString& name : bundled) {
            const QString path = styleHelper.resolveBundledPath(name);
            if (!path.isEmpty()) {
                m_bundledThemeCombo->addItem(name, QDir::toNativeSeparators(path));
            }
        }
        const int nextRow = stylingLayout->rowCount();
        stylingLayout->addWidget(bundledLabel, nextRow, 0);
        stylingLayout->addWidget(m_bundledThemeCombo, nextRow, 1);
        auto* iconHint = new QLabel(tr("For the dark theme, choose Dark under Icons Styling."), this);
        iconHint->setWordWrap(true);
        stylingLayout->addWidget(iconHint, nextRow + 1, 0, 1, 2);
    }

    connect(pbMain, &QToolButton::clicked, this, &LC_WidgetOptionsDialog::onpbMainClicked);
    connect(pbAccent, &QToolButton::clicked, this, &LC_WidgetOptionsDialog::onpbAccentClicked);
    connect(pbBack, &QToolButton::clicked, this, &LC_WidgetOptionsDialog::onpbBackClicked);

    connect(pbAdvancedIcons, &QPushButton::clicked, this, &LC_WidgetOptionsDialog::showAdvancedSetup);

    LC_GROUP("Widgets");{
        bool allow_style = LC_GET_BOOL("AllowStyle", false);
        style_checkbox->setChecked(allow_style);
        style_combobox->addItems(QStyleFactory::keys());
        if (allow_style) {
            QString a_style = LC_GET_STR("Style", "");
            if (!a_style.isEmpty()) {
                int index = style_combobox->findText(a_style);
                style_combobox->setCurrentIndex(index);
            }
        }

        const QString sheet_path = LC_GET_STR("StyleSheet", "");
        if (sheet_path.startsWith(QLatin1String("bundled:"))) {
            m_bundledStyleSheetName = sheet_path.mid(8);
            const QString resolved = styleHelper.resolveBundledPath(m_bundledStyleSheetName);
            stylesheet_field->setText(resolved.isEmpty() ? sheet_path : QDir::toNativeSeparators(resolved));
        }
        else {
            // Older bundled selections were saved as a bare file name. If a
            // file of that name exists in the working directory it is custom.
            if (!QFile::exists(sheet_path) && !sheet_path.contains('/') && !sheet_path.contains('\\')) {
                for (const QString& name : bundled) {
                    if (sheet_path == name || sheet_path == name + QLatin1String(".qss")) {
                        const QString resolved = styleHelper.resolveBundledPath(name);
                        if (!resolved.isEmpty()) {
                            m_bundledStyleSheetName = name;
                            stylesheet_field->setText(QDir::toNativeSeparators(resolved));
                            break;
                        }
                    }
                }
            }
            if (m_bundledStyleSheetName.isEmpty()) {
                m_customStyleSheetPath = sheet_path;
                stylesheet_field->setText(sheet_path);
            }
        }
        // on unless switched off, so a style sheet saved before this checkbox existed stays applied
        stylesheet_checkbox->setChecked(LC_GET_BOOL("AllowStyleSheet", true));

        // bool allow_theme = LC_GET_BOOL("AllowTheme", false);
        // theme_checkbox->setChecked(allow_theme);

        bool allow_toolbar_icon_size = LC_GET_BOOL("AllowToolbarIconSize", false);
        toolbar_icon_size_checkbox->setChecked(allow_toolbar_icon_size);

        int toolbar_icon_size = LC_GET_INT("ToolbarIconSize", 24);
        toolbar_icon_size_spinbox->setValue(toolbar_icon_size);

        bool allow_statusbar_height = LC_GET_BOOL("AllowStatusbarHeight", false);
        statusbar_height_checkbox->setChecked(allow_statusbar_height);

        int statusbar_height = LC_GET_INT("StatusbarHeight", 32);
        statusbar_height_spinbox->setValue(statusbar_height);

        bool allow_statusbar_fontsize = LC_GET_BOOL("AllowStatusbarFontSize", false);
        statusbar_fontsize_checkbox->setChecked(allow_statusbar_fontsize);

        int statusbar_fontsize = LC_GET_INT("StatusbarFontSize", 12);
        statusbar_fontsize_spinbox->setValue(statusbar_fontsize);

        int leftToolbarColumnsCount = LC_GET_INT("LeftToolbarColumnsCount", 5);
        sbLeftTBColumnCount->setValue(leftToolbarColumnsCount);

        int leftToolbarAllColumnsCount = LC_GET_INT("LeftToolbarAllColumnsCount", 5);
        sbLeftTBAllColumnCount->setValue(leftToolbarAllColumnsCount);

        bool leftToolbarFlatIcons = LC_GET_BOOL("LeftToolbarFlatIcons", true);
        cbLeftTBFlatButtons->setChecked(leftToolbarFlatIcons);

        bool leftToolbarAllFlatIcons = LC_GET_BOOL("LeftToolbarAllFlatIcons", true);
        cbLeftTBAllFlatButtons->setChecked(leftToolbarAllFlatIcons);

        int leftToolbarIconSize = LC_GET_INT("LeftToolbarIconSize", 24);
        sbLeftTBIconSize->setValue(leftToolbarIconSize);

        int leftToolbarAllIconSize = LC_GET_INT("LeftToolbarAllIconSize", 24);
        sbLeftTBAllIconSize->setValue(leftToolbarAllIconSize);

        bool dockWidgetsFlatIcons = LC_GET_BOOL("DockWidgetsFlatIcons", true);
        cbDockWidgetsFlatButtons->setChecked(dockWidgetsFlatIcons);

        bool pickValuesButtonsFlatIcons = LC_GET_BOOL("PickValueButtonsFlatIcons", true);
        cbFlatPickValuesButtons->setChecked(pickValuesButtonsFlatIcons);

        int docWidgetsIconSize = LC_GET_INT("DockWidgetsIconSize", 16);
        sbDocWidgtetIconSize->setValue(docWidgetsIconSize);

        bool allowDockNesting = LC_GET_BOOL("DockAllowNested", true);
        cbDockingAllowNested->setChecked(allowDockNesting);

        bool titleBarVertical = LC_GET_BOOL("DockTitleBarVertical", false);
        cbDockingVerticalTitleBar->setChecked(titleBarVertical);

        bool verticalTabs = LC_GET_BOOL("DockVerticalTabs", true);
        cbDockingVerticalTabs->setChecked(verticalTabs);
    }
    LC_GROUP_END();

    syncBundledThemeSelection();
    if (m_bundledThemeCombo) {
        connect(m_bundledThemeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, &LC_WidgetOptionsDialog::onBundledThemeSelected);
    }
    connect(stylesheet_field, &QLineEdit::textChanged, this, [this](const QString& path) {
        if (!m_updatingStyleSheet) {
            m_bundledStyleSheetName.clear();
            m_customStyleSheetPath = path;
            syncBundledThemeSelection();
        }
    });
    connect(stylesheet_checkbox, &QCheckBox::toggled, this, [this](bool) {
        if (!m_updatingStyleSheet) {
            syncBundledThemeSelection();
        }
    });

    bool useClassicalStatusBar = LC_GET_ONE_BOOL("Startup", "UseClassicStatusBar", false);

    statusbar_height_spinbox->setEnabled(useClassicalStatusBar);
    statusbar_height_checkbox->setEnabled(useClassicalStatusBar);
    statusbar_fontsize_checkbox->setEnabled(useClassicalStatusBar);
    statusbar_fontsize_spinbox->setEnabled(useClassicalStatusBar);

    m_iconColorsOptions.loadSettings();
    m_iconColorsOptions.mark();

    QString iconsOverrideDir = m_iconColorsOptions.getIconsOverridesDir();
    leIconsOverrideDir->setText(iconsOverrideDir);

    updateUIByOptions();
    connect(cbIconColorMain->lineEdit(), &QLineEdit::textEdited, this, &LC_WidgetOptionsDialog::onMainIconColorChanged);
    connect(cbIconColorAccent->lineEdit(), &QLineEdit::textEdited, this, &LC_WidgetOptionsDialog::onAccentIconColorChanged);
    connect(cbIconColorBack->lineEdit(), &QLineEdit::textEdited, this, &LC_WidgetOptionsDialog::onBackIconColorChanged);

    connect(tbOverridesDir, &QToolButton::clicked, this, &LC_WidgetOptionsDialog::setIconsOverrideFoler);

    const bool canWriteStyles = m_iconColorsOptions.canModifyUserStyles();
    const bool hasStyles = setupStylesCombobox();
    lblStyle->setEnabled(hasStyles);
    cbIconsStyle->setEnabled(hasStyles);
    pbStyleSave->setEnabled(canWriteStyles);
    QStringList userStyles;
    m_iconColorsOptions.getUserStyles(userStyles);
    pbRemoveStyle->setEnabled(canWriteStyles && !userStyles.isEmpty());
    if (hasStyles) {
        cbIconsStyle->insertItem(0, "");
        cbIconsStyle->setCurrentIndex(0);
    }
    connect(cbIconsStyle, &QComboBox::currentTextChanged, this, &LC_WidgetOptionsDialog::onStyleChanged);
    connect(pbStyleSave, &QPushButton::clicked, this, &LC_WidgetOptionsDialog::onSaveStylePressed);
    connect(pbRemoveStyle, &QPushButton::clicked, this, &LC_WidgetOptionsDialog::onRemoveStylePressed);

    bool cadSidebarUngrouped = LC_GET_ONE_BOOL("Startup", "CADSideBarUngrouped", false);
    gbCADWidgets->setEnabled(!cadSidebarUngrouped);
    gbCADWidgetsUngrouped->setEnabled(cadSidebarUngrouped);
}

void LC_WidgetOptionsDialog::onStyleChanged(const QString & /*val*/){
    const QString style = cbIconsStyle->currentText();
    if (!style.isEmpty()) {
        if (m_iconColorsOptions.loadFromFile(style)) {
            m_currentIconsStyleName = style;
            updateUIByOptions();
            applyIconColors();
        }
    }
}

bool LC_WidgetOptionsDialog::setupStylesCombobox() const {
    QStringList existingStyles;
    m_iconColorsOptions.getAvailableStyles(existingStyles);
    if (!existingStyles.isEmpty()) {
        for (const auto& style : std::as_const(existingStyles)) {
            cbIconsStyle->addItem(style);
        }
        return true;
    }
    return false;
}

void LC_WidgetOptionsDialog::updateStylesCombobox(QStringList options) const {
    options.clear();
    m_iconColorsOptions.getAvailableStyles(options);
    QStringList userStyles;
    m_iconColorsOptions.getUserStyles(userStyles);
    pbRemoveStyle->setEnabled(!userStyles.isEmpty() && m_iconColorsOptions.canModifyUserStyles());
    const QSignalBlocker blocker(cbIconsStyle);
    cbIconsStyle->clear();
    cbIconsStyle->addItem("");
    cbIconsStyle->addItems(options);
    cbIconsStyle->setEnabled(!options.isEmpty());
    lblStyle->setEnabled(!options.isEmpty());
}

void LC_WidgetOptionsDialog::onSaveStylePressed(){
    bool ok = false;
    QStringList options;
    m_iconColorsOptions.getAvailableStyles(options);
    const auto styleName = LC_InputTextDialog::getText(this, tr("Save Icons Style"), tr("Enter name of icons style:"), options, true, m_currentIconsStyleName, &ok);
    if (ok){
        if (m_iconColorsOptions.saveToFile(styleName)) {
            updateStylesCombobox(options);
        } else {
            QMessageBox::warning(this, tr("Save Icons Style"),
                                 tr("Could not save the icon style. Use a name containing English letters or digits, check for a file name conflict, and make sure the folder is writable."));
        }
    }
}

void LC_WidgetOptionsDialog::onRemoveStylePressed(){
    bool ok = false;
    QStringList options;
    m_iconColorsOptions.getUserStyles(options);
    const auto styleName = LC_InputTextDialog::getText(this, tr("Remove Icons Style"), tr("Select style to remove:"), options, false, m_currentIconsStyleName, &ok);
    if (ok) {
        if (m_iconColorsOptions.removeStyle(styleName)) {
            updateStylesCombobox(options);
        }
    }
}

void LC_WidgetOptionsDialog::setIconsOverrideFoler() {
    const QString folder = selectFolder(tr("Select External Icons Folder"));
    if (folder != nullptr) {
        leIconsOverrideDir->setText(QDir::toNativeSeparators(folder));
    }
}

QString LC_WidgetOptionsDialog::selectFolder(const QString& title) {
    QString folder = nullptr;
    QFileDialog dlg(this);
    if (title != nullptr) {
        const QString dlgTitle = title;
        dlg.setWindowTitle(dlgTitle);
    }
    dlg.setFileMode(QFileDialog::Directory);
    dlg.setOption(QFileDialog::ShowDirsOnly);

    if (dlg.exec() != 0) {
        folder = dlg.selectedFiles().at(0);
    }
    return folder;
}

void LC_WidgetOptionsDialog::updateUIByOptions() const {
    const QString colorMain = m_iconColorsOptions.getColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState, LC_SVGIconEngineAPI::Main);
    const QString colorAccent = m_iconColorsOptions.getColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState, LC_SVGIconEngineAPI::Accent);
    const QString colorBack = m_iconColorsOptions.getColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState, LC_SVGIconEngineAPI::Background);

    cbIconColorMain->setCurrentText(colorMain);
    cbIconColorAccent->setCurrentText(colorAccent);
    cbIconColorBack->setCurrentText(colorBack);
}

void LC_WidgetOptionsDialog::onpbMainClicked() {
    const QString colorName = setComboBoxColor(cbIconColorMain);
    if (!colorName.isEmpty()) {
        onMainIconColorChanged(colorName);
    }
}

void LC_WidgetOptionsDialog::onpbAccentClicked() {
    const QString colorName = setComboBoxColor(cbIconColorAccent);
    if (!colorName.isEmpty()) {
        onAccentIconColorChanged(colorName);
    }
}

void LC_WidgetOptionsDialog::onpbBackClicked() {
    const QString colorName = setComboBoxColor(cbIconColorBack);
    if (!colorName.isEmpty()) {
        onBackIconColorChanged(colorName);
    }
}

void LC_WidgetOptionsDialog::onMainIconColorChanged(const QString &value){
    m_iconColorsOptions.setColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState, LC_SVGIconEngineAPI::Main, value);
    applyIconColors();
}

void LC_WidgetOptionsDialog::onAccentIconColorChanged(const QString &value){
    m_iconColorsOptions.setColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState, LC_SVGIconEngineAPI::Accent, value);
    applyIconColors();
}

void LC_WidgetOptionsDialog::onBackIconColorChanged(const QString &value){
    m_iconColorsOptions.setColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState, LC_SVGIconEngineAPI::Background, value);
    applyIconColors();
}

QString LC_WidgetOptionsDialog::setComboBoxColor(const QComboBox *combo) {
    const QColor current = QColor::fromString(combo->lineEdit()->text());

    QColorDialog dlg;
    // dlg.setCustomColor(0, custom.rgb());

    const QColor color = dlg.getColor(current, this, tr("Select Color"), QColorDialog::DontUseNativeDialog);
    if (color.isValid()) {
        auto colorName = color.name();
        combo->lineEdit()->setText(colorName);
        return colorName;
    }
    return "";
}

void LC_WidgetOptionsDialog::accept() {
    LC_GROUP_GUARD("Widgets");
    {
        const bool allow_style = style_checkbox->isChecked();
        LC_SET("AllowStyle", allow_style);
        if (allow_style) {
            const QString style = style_combobox->currentText();
            LC_SET("Style", style);
            QApplication::setStyle(QStyleFactory::create(style)); // fixme - sand - move to style helper?
        }

        const auto& appWindow = QC_ApplicationWindow::getAppWindow(); // fixme - avoid static?

        const QString sheet_path = m_bundledStyleSheetName.isEmpty()
            ? stylesheet_field->text()
            : QStringLiteral("bundled:") + m_bundledStyleSheetName;
        const bool allow_sheet = stylesheet_checkbox->isChecked();
        LC_SET("StyleSheet", sheet_path);
        LC_SET("AllowStyleSheet", allow_sheet);
        if (appWindow->loadStyleSheet(allow_sheet ? sheet_path : QString())) {
           // nothing to do
        }

        const bool pickValuesButtonsFlatIcons = cbFlatPickValuesButtons->isChecked();
        LC_SET("PickValueButtonsFlatIcons", pickValuesButtonsFlatIcons);

        const bool allow_theme = false; //theme_checkbox->isChecked();
        LC_SET("AllowTheme", allow_theme);
        const bool allow_toolbar_icon_size = toolbar_icon_size_checkbox->isChecked();
        LC_SET("AllowToolbarIconSize", allow_toolbar_icon_size);
        if (allow_toolbar_icon_size) {
            const int toolbar_icon_size = toolbar_icon_size_spinbox->value();
            LC_SET("ToolbarIconSize", toolbar_icon_size);
            appWindow->setIconSize(QSize(toolbar_icon_size, toolbar_icon_size));
        }

        const bool allow_statusbar_fontsize = statusbar_fontsize_checkbox->isChecked();
        LC_SET("AllowStatusbarFontSize", allow_statusbar_fontsize);
        if (allow_statusbar_fontsize) {
            const int statusbar_fontsize = statusbar_fontsize_spinbox->value();
            LC_SET("StatusbarFontSize", statusbar_fontsize);
            QFont font;
            font.setPointSize(statusbar_fontsize);
            appWindow->statusBar()->setFont(font);
        }

        const bool allow_statusbar_height = statusbar_height_checkbox->isChecked();
        LC_SET("AllowStatusbarHeight", allow_statusbar_height);
        if (allow_statusbar_height) {
            const int statusbar_height = statusbar_height_spinbox->value();
            LC_SET("StatusbarHeight", statusbar_height);
            appWindow->statusBar()->setMinimumHeight(statusbar_height);
        }

        const int columnCount = sbLeftTBColumnCount->value();
        LC_SET("LeftToolbarColumnsCount", columnCount);

        const int columnCountAll = sbLeftTBAllColumnCount->value();
        LC_SET("LeftToolbarAllColumnsCount", columnCountAll);


        LC_SET("LeftToolbarFlatIcons", cbLeftTBFlatButtons->isChecked());
        LC_SET("LeftToolbarAllFlatIcons", cbLeftTBAllFlatButtons->isChecked());

        LC_SET("LeftToolbarIconSize", sbLeftTBIconSize->value());
        LC_SET("LeftToolbarAllIconSize", sbLeftTBAllIconSize->value());

        LC_SET("DockWidgetsFlatIcons", cbDockWidgetsFlatButtons->isChecked());
        LC_SET("DockWidgetsIconSize", sbDocWidgtetIconSize->value());


        const bool allowDockNesting =cbDockingAllowNested->isChecked();
        LC_SET("DockAllowNested", allowDockNesting);

        const bool titleBarVertical = cbDockingVerticalTitleBar->isChecked();
        LC_SET("DockTitleBarVertical", titleBarVertical);

        const bool verticalTabs = cbDockingVerticalTabs->isChecked();
        LC_SET("DockVerticalTabs", verticalTabs);

        LC_WidgetFactory::updateDockOptions(appWindow.get(), allowDockNesting, verticalTabs);
        LC_WidgetFactory::updateDockWidgetsTitleBarType(appWindow.get(), titleBarVertical);
    }

    m_iconColorsOptions.setColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState, LC_SVGIconEngineAPI::Main, cbIconColorMain->currentText());
    m_iconColorsOptions.setColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState, LC_SVGIconEngineAPI::Accent, cbIconColorAccent->currentText());
    m_iconColorsOptions.setColor(LC_SVGIconEngineAPI::AnyMode, LC_SVGIconEngineAPI::AnyState, LC_SVGIconEngineAPI::Background, cbIconColorBack->currentText());

    const QString iconsOverrideDir = leIconsOverrideDir->text();
    m_iconColorsOptions.setIconsOverridesDir(iconsOverrideDir);

    applyIconColors();
    m_iconColorsOptions.save();

    if (m_iconColorsOptions.isIconOverridesChanged()) {
        QMessageBox::warning(this, tr("Preferences"),
                             tr("Icons overrides directory changed. Please restart the application to apply."));
    }

    LC_Dialog::accept();
}

void LC_WidgetOptionsDialog::reject(){
    m_iconColorsOptions.restore();
    applyIconColors();
    LC_Dialog::reject();
}

void LC_WidgetOptionsDialog::showAdvancedSetup(){
    LC_DlgIconsSetup dlg(this);
    auto copy = LC_IconColorsOptions(m_iconColorsOptions);
    dlg.setIconsOptions(&copy);
    if (dlg.exec() == Accepted){
        m_iconColorsOptions.apply(copy);
        updateUIByOptions();
        applyIconColors();
    }
}

/**
 * NOTE: This method properly called only on closing of the dialog. Calling it when modal dialog is open, does lead to clearing pixmap cached and invalidation
 * of icons (and so re-expanding templates in icon engine) at least under Windows. Don't have idea why it's so...
 */

void LC_WidgetOptionsDialog::applyIconColors(){
    m_iconColorsOptions.applyOptions();
    QPixmapCache::clear();
    const auto& appWindow = QC_ApplicationWindow::getAppWindow();
    if (appWindow != nullptr) {
        appWindow->fireIconsRefresh();
    }
    appWindow->update();
    appWindow->repaint();
    QApplication::processEvents();
}

void LC_WidgetOptionsDialog::syncBundledThemeSelection() {
    if (!m_bundledThemeCombo) {
        return;
    }
    int index = 0;
    if (stylesheet_checkbox->isChecked()) {
        index = 1;
        if (!m_bundledStyleSheetName.isEmpty()) {
            for (int i = 2; i < m_bundledThemeCombo->count(); ++i) {
                if (m_bundledThemeCombo->itemText(i) == m_bundledStyleSheetName) {
                    index = i;
                    break;
                }
            }
        }
    }
    const QSignalBlocker blocker(m_bundledThemeCombo);
    m_bundledThemeCombo->setCurrentIndex(index);
}

void LC_WidgetOptionsDialog::onBundledThemeSelected(int index) {
    if (!m_bundledThemeCombo || index < 0 || index >= m_bundledThemeCombo->count()) {
        return;
    }
    m_updatingStyleSheet = true;
    if (index == 0) {
        // Keep the saved path when disabling the style sheet (issue #2297).
        stylesheet_checkbox->setChecked(false);
    }
    else if (index == 1) {
        m_bundledStyleSheetName.clear();
        stylesheet_field->setText(m_customStyleSheetPath);
        stylesheet_checkbox->setChecked(true);
    }
    else {
        m_bundledStyleSheetName = m_bundledThemeCombo->itemText(index);
        stylesheet_field->setText(m_bundledThemeCombo->itemData(index).toString());
        stylesheet_checkbox->setChecked(true);
    }
    m_updatingStyleSheet = false;
}

void LC_WidgetOptionsDialog::chooseStyleSheet(){
    const QString path = QFileDialog::getOpenFileName(this, tr("Select Style Sheet"), QString(), tr("Qt Style Sheets (*.qss);;All Files (*)"));
    if (!path.isEmpty()){
        m_bundledStyleSheetName.clear();
        m_customStyleSheetPath = QDir::toNativeSeparators(path);
        stylesheet_field->setText(m_customStyleSheetPath);
        stylesheet_checkbox->setChecked(true);
        syncBundledThemeSelection();
    }
}
