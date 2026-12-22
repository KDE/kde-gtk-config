/*
 * SPDX-FileCopyrightText: 2019 Mikhail Zolotukhin <zomial@protonmail.com>
 * SPDX-FileCopyrightText: 2019 Nicolas Fella <nicolas.fella@gmx.de>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#pragma once

#include <KConfigWatcher>
#include <KDEDModule>

#include "configvalueprovider.h"

class GSDManager;
class QTimer;

class Q_DECL_EXPORT GtkConfig : public KDEDModule
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.GtkConfig")

public:
    GtkConfig(QObject *parent, const QVariantList &args);
    ~GtkConfig();

    void setFixed() const;
    void setFont() const;
    void setIconTheme() const;
    void setSoundTheme() const;
    void setEventSoundsEnabled() const;
    void setCursorTheme() const;
    void setCursorSize() const;
    void setIconsOnButtons() const;
    void setIconsInMenus() const;
    void setToolbarStyle() const;
    void setScrollbarBehavior() const;
    void setDoubleClickInterval() const;
    void setCursorBlinkRate() const;
    void setDarkThemePreference() const;
    void setWindowDecorationsAppearance() const;
    void setWindowDecorationsButtonsOrder() const;
    void setColorizeAdwaita() const;
    void setEnableAnimations() const;
    void setGlobalScale() const;
    void setTextScale() const;
    void setColors() const;

    void applyAllSettings() const;
    void applyColorScheme() const;

public Q_SLOTS:
    Q_SCRIPTABLE void setGtkTheme(const QString &themeName) const;
    Q_SCRIPTABLE QString gtkTheme() const;

    void onKdeglobalsSettingsChange(const KConfigGroup &group, const QByteArrayList &names) const;
    void onKWinSettingsChange(const KConfigGroup &group, const QByteArrayList &names) const;
    void onKCMInputSettingsChange(const KConfigGroup &group, const QByteArrayList &names) const;
    void onBreezeSettingsChange(const KConfigGroup &group, const QByteArrayList &names) const;
    void onGlobalSettingsChange(int type, int arg) const;
    void onPortalSettingChange(const QString &group, const QString &key) const;

private:
    QScopedPointer<ConfigValueProvider> configValueProvider;
    KConfigWatcher::Ptr kdeglobalsConfigWatcher;
    KConfigWatcher::Ptr kwinConfigWatcher;
    KConfigWatcher::Ptr kcminputConfigWatcher;
    KConfigWatcher::Ptr breezeConfigWatcher;
    void setGtk2Theme(const QString &themeName, const bool preferDarkTheme) const;
    void reloadGtkTheme() const;
    QTimer *m_highContrastRestoreTimer = nullptr;

    GSDManager *m_gsdManager = nullptr;
};
