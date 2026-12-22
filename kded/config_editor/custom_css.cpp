// SPDX-FileCopyrightText: 2019, 2022 Mikhail Zolotukhin <zomial@protonmail.com>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "custom_css.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>

#include "config_editor/settings_ini.h"
#include "config_editor/utils.h"

namespace CustomCssEditor
{
namespace
{

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// Writing unchanged files makes GTK reload them for nothing
void writeIfChanged(const QString &path, const QByteArray &contents)
{
    if (readFile(path) != contents) {
        if (QFile file(path); file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            file.write(contents);
        }
    }
}

void saveWindowDecorationsToAssets(const QStringList &windowDecorationsButtonsImages)
{
    for (auto gtkVersion : Utils::s_gtkVersions) {
        auto assetsFolderPath = Utils::configDirPath(gtkVersion) + QStringLiteral("/assets");
        auto assetsFolder = QDir(assetsFolderPath);

        if (!assetsFolder.exists()) {
            assetsFolder.mkpath(QStringLiteral("."));
        }

        for (const auto &buttonImagePath : windowDecorationsButtonsImages) {
            const QString destination = assetsFolder.path() + '/' + QFileInfo(buttonImagePath).fileName();
            writeIfChanged(destination, readFile(buttonImagePath));
        }
    }
    for (const auto &buttonImagePath : windowDecorationsButtonsImages) {
        QFile(buttonImagePath).remove();
    }
}

void addWindowDecorationsCssFile()
{
    for (auto gtkVersion : Utils::s_gtkVersions) {
        QFile windowDecorationsCss{
            QStandardPaths::locate(QStandardPaths::GenericDataLocation, QString("/themes/Breeze/window_decorations%1.css").arg(gtkVersion))};

        auto windowDecorationsDestination = Utils::configDirPath(gtkVersion) + QStringLiteral("/window_decorations.css");

        QFile(windowDecorationsDestination).remove();
        windowDecorationsCss.copy(windowDecorationsDestination);
    }
}

void setImportStatement(int gtkVersion, const QByteArray &statement, bool enabled)
{
    auto gtkCssPath = Utils::configDirPath(gtkVersion) + QStringLiteral("/gtk.css");
    QByteArray gtkCssContents = readFile(gtkCssPath).trimmed();

    if (!enabled) {
        gtkCssContents.replace('\n' + statement, QByteArray()).replace(statement, QByteArray());
    } else if (!gtkCssContents.contains(statement)) {
        gtkCssContents.append('\n' + statement);
    }

    writeIfChanged(gtkCssPath, gtkCssContents);
}

void removeWindowDecorationsCSS()
{
    for (auto gtkVersion : Utils::s_gtkVersions) {
        QFile windowsDecorationsCss(Utils::configDirPath(gtkVersion) + QStringLiteral("/window_decorations.css"));
        windowsDecorationsCss.remove();
    }
}

void modifyColorsCssFile(const QMap<QString, QColor> &colorsDefinitions)
{
    QByteArray colorsCss;
    QTextStream colorsCssStream(&colorsCss);
    for (auto it = colorsDefinitions.cbegin(); it != colorsDefinitions.cend(); it++) {
        colorsCssStream << QStringLiteral("@define-color %1 %2;\n").arg(it.key(), it.value().name());
    }
    colorsCssStream.flush();

    // GTK 4 first, it has no module to reload colors.css when it changes
    for (const int gtkVersion : {4, 3}) {
        writeIfChanged(Utils::configDirPath(gtkVersion) + QStringLiteral("/colors.css"), colorsCss);
    }
}
}

void addGtkModule(const QString &moduleName)
{
    const QString currentModulesString = SettingsIniEditor::value(QStringLiteral("gtk-modules"));

    if (currentModulesString.contains(moduleName)) {
        return;
    }

    if (currentModulesString.isEmpty()) { // No modules
        SettingsIniEditor::setValue(QStringLiteral("gtk-modules"), moduleName, 3);
    } else {
        SettingsIniEditor::setValue(QStringLiteral("gtk-modules"), QStringLiteral("%1:%2").arg(currentModulesString, moduleName), 3);
    }
}

void setColors(const QMap<QString, QColor> &colorsDefinitions)
{
    modifyColorsCssFile(colorsDefinitions);
    for (auto gtkVersion : Utils::s_gtkVersions) {
        setImportStatement(gtkVersion, QByteArrayLiteral("@import 'colors.css';"), true);
    }
    // addGtkModule is called in GtkConfig::setColors
}

void setCustomClientSideDecorations(const QStringList &windowDecorationsButtonsImages)
{
    saveWindowDecorationsToAssets(windowDecorationsButtonsImages);
    addWindowDecorationsCssFile();
    setImportStatement(4, QByteArrayLiteral("@import 'window_decorations.css';"), true);
    addGtkModule(QStringLiteral("window-decorations-gtk-module"));
}

void disableCustomClientSideDecorations()
{
    removeWindowDecorationsCSS();
    setImportStatement(4, QByteArrayLiteral("@import 'window_decorations.css';"), false);
}

void enableAdwaitaColors()
{
    const QString destination = Utils::configDirPath(4) + QStringLiteral("/adwaita_colors.css");
    QFile::remove(destination);
    QFile::copy(QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("/themes/Breeze/adwaita_colors.css")), destination);
    setImportStatement(4, QByteArrayLiteral("@import 'adwaita_colors.css';"), true);
}

void disableAdwaitaColors()
{
    QFile::remove(Utils::configDirPath(4) + QStringLiteral("/adwaita_colors.css"));
    setImportStatement(4, QByteArrayLiteral("@import 'adwaita_colors.css';"), false);
}

}
