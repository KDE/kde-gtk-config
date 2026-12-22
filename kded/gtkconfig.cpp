/*
 * SPDX-FileCopyrightText: 2019 Mikhail Zolotukhin <zomial@protonmail.com>
 * SPDX-FileCopyrightText: 2019 Nicolas Fella <nicolas.fella@gmx.de>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#include "gtkconfig.h"

#include <KColorScheme>
#include <KConfigGroup>
#include <KPluginFactory>
#include <KWindowSystem>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDateTime>
#include <QFile>
#include <QFont>
#include <QGuiApplication>
#include <QTimer>

#include <algorithm>
#include <cmath>

#include "config_editor/custom_css.h"
#include "config_editor/gsettings.h"
#include "config_editor/gtk2.h"
#include "config_editor/settings_ini.h"
#include "config_editor/utils.h"
#include "gsd-manager/gsd-manager.h"

K_PLUGIN_CLASS_WITH_JSON(GtkConfig, "gtkconfig.json")

namespace
{
constexpr char a11ySchema[] = "org.gnome.desktop.a11y.interface";
constexpr char highContrastRestoreKey[] = "HighContrastRestore";

KConfigGroup stateGroup()
{
    return {KSharedConfig::openStateConfig(), QStringLiteral("GtkConfig")};
}

void restoreHighContrast()
{
    KConfigGroup state = stateGroup();
    if (state.hasKey(highContrastRestoreKey)) {
        GSettingsEditor::setValueNow("high-contrast", state.readEntry(highContrastRestoreKey, false), a11ySchema);
        state.deleteEntry(highContrastRestoreKey);
        state.sync();
    }
}
}

GtkConfig::GtkConfig(QObject *parent, const QVariantList &)
    : KDEDModule(parent)
    , configValueProvider(new ConfigValueProvider())
    , kdeglobalsConfigWatcher(KConfigWatcher::create(KSharedConfig::openConfig()))
    , kwinConfigWatcher(KConfigWatcher::create(KSharedConfig::openConfig(QStringLiteral("kwinrc"))))
    , kcminputConfigWatcher(KConfigWatcher::create(KSharedConfig::openConfig(QStringLiteral("kcminputrc"))))
    , breezeConfigWatcher(KConfigWatcher::create(KSharedConfig::openConfig(QStringLiteral("breezerc"))))
{
    restoreHighContrast();

    QDBusConnection dbus = QDBusConnection::sessionBus();
    dbus.registerService(QStringLiteral("org.kde.GtkConfig"));
    dbus.registerObject(QStringLiteral("/GtkConfig"), this, QDBusConnection::ExportScriptableSlots);

    if (qgetenv("GTK_USE_PORTAL") != "1" && KWindowSystem::isPlatformWayland()) {
        m_gsdManager = new GSDManager(this);
    }

    connect(kdeglobalsConfigWatcher.data(), &KConfigWatcher::configChanged, this, &GtkConfig::onKdeglobalsSettingsChange);
    connect(kwinConfigWatcher.data(), &KConfigWatcher::configChanged, this, &GtkConfig::onKWinSettingsChange);
    connect(kcminputConfigWatcher.data(), &KConfigWatcher::configChanged, this, &GtkConfig::onKCMInputSettingsChange);
    connect(breezeConfigWatcher.data(), &KConfigWatcher::configChanged, this, &GtkConfig::onBreezeSettingsChange);
    dbus.connect(QString(),
                 QStringLiteral("/KGlobalSettings"),
                 QStringLiteral("org.kde.KGlobalSettings"),
                 QStringLiteral("notifyChange"),
                 this,
                 SLOT(onGlobalSettingsChange(int, int)));

    // Running while high-contrast is flipped by reloadGtkTheme, restores it if the portal never reports the flip
    m_highContrastRestoreTimer = new QTimer(this);
    m_highContrastRestoreTimer->setSingleShot(true);
    m_highContrastRestoreTimer->setInterval(250);
    connect(m_highContrastRestoreTimer, &QTimer::timeout, this, &restoreHighContrast);
    dbus.connect(QStringLiteral("org.freedesktop.portal.Desktop"),
                 QStringLiteral("/org/freedesktop/portal/desktop"),
                 QStringLiteral("org.freedesktop.portal.Settings"),
                 QStringLiteral("SettingChanged"),
                 this,
                 SLOT(onPortalSettingChange(QString, QString)));

    Gtk2ConfigEditor::removeLegacyStrings();
    applyAllSettings();
    applyColorScheme();
}

GtkConfig::~GtkConfig()
{
    restoreHighContrast();

    QDBusConnection dbus = QDBusConnection::sessionBus();
    dbus.unregisterService(QStringLiteral("org.kde.GtkConfig"));
    dbus.unregisterObject(QStringLiteral("/GtkConfig"));
}

void GtkConfig::setGtk2Theme(const QString &themeName, const bool preferDarkTheme) const
{
    const QString possiblyDarkThemeName = Utils::gtk2ThemeName(themeName, preferDarkTheme);

    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-theme-name"), possiblyDarkThemeName);

    // The XSettings module has no other way to learn about a theme set through this module
    QDBusMessage themeChanged =
        QDBusMessage::createSignal(QStringLiteral("/GtkConfig"), QStringLiteral("org.kde.GtkConfig"), QStringLiteral("gtk2ThemeChanged"));
    themeChanged << possiblyDarkThemeName;
    QDBusConnection::sessionBus().send(themeChanged);
}

void GtkConfig::setGtkTheme(const QString &themeName) const
{
    // Setting the current theme again reloads it
    if (themeName == gtkTheme()) {
        QTimer::singleShot(0, this, [this] {
            reloadGtkTheme();
        });
    }

    setGtk2Theme(themeName, configValueProvider->preferDarkTheme());
    GSettingsEditor::setValue("gtk-theme", themeName);
    SettingsIniEditor::setValue(QStringLiteral("gtk-theme-name"), themeName);

    // Window decorations are part of the theme, in case of Breeze we inject custom ones from KWin
    setWindowDecorationsAppearance();
    setColorizeAdwaita();
}

QString GtkConfig::gtkTheme() const
{
    return SettingsIniEditor::value(QStringLiteral("gtk-theme-name"));
}

void GtkConfig::reloadGtkTheme() const
{
    // Cycling the high-contrast or color-scheme causes gtk to reload its theme
    // toggling instantly through gettings can cause a race with the portal preventing the apps from seeing the change
    // same thing can happen on the dark/light flip so we always call this.
    if (!m_highContrastRestoreTimer->isActive()) {
        const bool highContrast = GSettingsEditor::boolValue("high-contrast", a11ySchema);
        KConfigGroup state = stateGroup();
        state.writeEntry(highContrastRestoreKey, highContrast);
        state.sync();
        GSettingsEditor::setValueNow("high-contrast", !highContrast, a11ySchema);
        m_highContrastRestoreTimer->start();
    }
    // bump the colors.css else firefox gets stuck.
    if (QFile file(Utils::configDirPath(3) + QStringLiteral("/colors.css")); file.open(QIODevice::ReadOnly)) {
        file.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
    }
}

void GtkConfig::setFixed() const
{
    const QString configfixedName = configValueProvider->fixedName(true);
    GSettingsEditor::setValue("monospace-font-name", configfixedName);
}

void GtkConfig::setFont() const
{
    const QString configFontName = configValueProvider->fontName(false);
    const QString configFontNameGsettings = configValueProvider->fontName(true);
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-font-name"), configFontName);
    GSettingsEditor::setValue("document-font-name", configFontNameGsettings);
    GSettingsEditor::setValue("font-name", configFontNameGsettings);
    SettingsIniEditor::setValue(QStringLiteral("gtk-font-name"), configFontName);
}

void GtkConfig::setIconTheme() const
{
    const QString iconThemeName = configValueProvider->iconThemeName();
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-icon-theme-name"), iconThemeName);
    GSettingsEditor::setValue("icon-theme", iconThemeName);
    SettingsIniEditor::setValue(QStringLiteral("gtk-icon-theme-name"), iconThemeName);
}

void GtkConfig::setSoundTheme() const
{
    const QString soundThemeName = configValueProvider->soundThemeName();
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-sound-theme-name"), soundThemeName);
    GSettingsEditor::setValue("theme-name", soundThemeName, "org.gnome.desktop.sound");
    SettingsIniEditor::setValue(QStringLiteral("gtk-sound-theme-name"), soundThemeName);
}

void GtkConfig::setEventSoundsEnabled() const
{
    const bool soundsEnabled = configValueProvider->eventSoundsEnabled();
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-enable-event-sounds"), soundsEnabled);
    GSettingsEditor::setValue("event-sounds", soundsEnabled, "org.gnome.desktop.sound");
    SettingsIniEditor::setValue(QStringLiteral("gtk-enable-event-sounds"), soundsEnabled);
}

void GtkConfig::setCursorTheme() const
{
    const QString cursorThemeName = configValueProvider->cursorThemeName();
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-cursor-theme-name"), cursorThemeName);
    GSettingsEditor::setValue("cursor-theme", cursorThemeName);
    SettingsIniEditor::setValue(QStringLiteral("gtk-cursor-theme-name"), cursorThemeName);
}

void GtkConfig::setCursorSize() const
{
    const int cursorSize = configValueProvider->cursorSize();
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-cursor-theme-size"), cursorSize);
    GSettingsEditor::setValue("cursor-size", cursorSize);
    SettingsIniEditor::setValue(QStringLiteral("gtk-cursor-theme-size"), cursorSize);
}

void GtkConfig::setIconsOnButtons() const
{
    const bool iconsOnButtonsConfigValue = configValueProvider->iconsOnButtons();
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-button-images"), iconsOnButtonsConfigValue);
    // Deprecated in GTK 4
    SettingsIniEditor::setValue(QStringLiteral("gtk-button-images"), iconsOnButtonsConfigValue, 3);
}

void GtkConfig::setIconsInMenus() const
{
    const bool iconsInMenusConfigValue = configValueProvider->iconsInMenus();
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-menu-images"), iconsInMenusConfigValue);
    // Deprecated in GTK 4
    SettingsIniEditor::setValue(QStringLiteral("gtk-menu-images"), iconsInMenusConfigValue, 3);
}

void GtkConfig::setToolbarStyle() const
{
    const int toolbarStyle = configValueProvider->toolbarStyle();
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-toolbar-style"), toolbarStyle);
    GSettingsEditor::setValueAsEnum("toolbar-style", toolbarStyle);
    // Deprecated in GTK 4
    SettingsIniEditor::setValue(QStringLiteral("gtk-toolbar-style"), toolbarStyle, 3);
}

void GtkConfig::setScrollbarBehavior() const
{
    const bool scrollbarBehavior = configValueProvider->scrollbarBehavior();
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-primary-button-warps-slider"), scrollbarBehavior);
    SettingsIniEditor::setValue(QStringLiteral("gtk-primary-button-warps-slider"), scrollbarBehavior);
}

void GtkConfig::setDoubleClickInterval() const
{
    const int doubleClickInterval = configValueProvider->doubleClickInterval();
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-double-click-time"), doubleClickInterval);
    GSettingsEditor::setValue("double-click", doubleClickInterval, "org.gnome.desktop.peripherals.mouse");
    SettingsIniEditor::setValue(QStringLiteral("gtk-double-click-time"), doubleClickInterval);
}

void GtkConfig::setCursorBlinkRate() const
{
    const bool cursorBlinkEnabled = configValueProvider->cursorBlinkRate() > 0;
    // Range for cusor-blink-time in GSettings.
    int cursorBlinkRate = qBound(100, configValueProvider->cursorBlinkRate(), 2500);
    // Qt's GTK 3 platform theme didn't honor blink enabled properly before,
    // set a sane default value when it's off to keep it from blinking like crazy.
    if (!cursorBlinkEnabled) {
        cursorBlinkRate = 1000;
    }

    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-cursor-blink"), cursorBlinkEnabled);
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-cursor-blink-time"), cursorBlinkRate);
    GSettingsEditor::setValue("cursor-blink", cursorBlinkEnabled, "org.gnome.desktop.interface");
    GSettingsEditor::setValue("cursor-blink-time", cursorBlinkRate, "org.gnome.desktop.interface");
    SettingsIniEditor::setValue(QStringLiteral("gtk-cursor-blink"), cursorBlinkEnabled);
    SettingsIniEditor::setValue(QStringLiteral("gtk-cursor-blink-time"), cursorBlinkRate);
}

void GtkConfig::setDarkThemePreference() const
{
    const bool preferDarkTheme = configValueProvider->preferDarkTheme();
    SettingsIniEditor::setValue(QStringLiteral("gtk-application-prefer-dark-theme"), preferDarkTheme);
    // https://gitlab.gnome.org/GNOME/gsettings-desktop-schemas/-/blob/master/headers/gdesktop-enums.h
    GSettingsEditor::setValueAsEnum("color-scheme",
                                    preferDarkTheme ? 1 /*G_DESKTOP_COLOR_SCHEME_PREFER_DARK*/ : 2 /*G_DESKTOP_COLOR_SCHEME_PREFER_LIGHT*/,
                                    "org.gnome.desktop.interface");
    setGtk2Theme(gtkTheme(), preferDarkTheme);
}

void GtkConfig::setWindowDecorationsAppearance() const
{
    if (gtkTheme() == QStringLiteral("Breeze")) { // Only Breeze GTK supports custom decoration buttons
        const auto windowDecorationsButtonsImages = configValueProvider->windowDecorationsButtonsImages();
        CustomCssEditor::setCustomClientSideDecorations(windowDecorationsButtonsImages);
    } else {
        CustomCssEditor::disableCustomClientSideDecorations();
    }
}

void GtkConfig::setColorizeAdwaita() const
{
    if (configValueProvider->colorizeAdwaitaApps()) {
        CustomCssEditor::enableAdwaitaColors();
    } else {
        CustomCssEditor::disableAdwaitaColors();
    }
}

void GtkConfig::setWindowDecorationsButtonsOrder() const
{
    const QString windowDecorationsButtonOrder = configValueProvider->windowDecorationsButtonsOrder();
    GSettingsEditor::setValue("button-layout", windowDecorationsButtonOrder, "org.gnome.desktop.wm.preferences");
    SettingsIniEditor::setValue(QStringLiteral("gtk-decoration-layout"), windowDecorationsButtonOrder);
}

void GtkConfig::setEnableAnimations() const
{
    const bool enableAnimations = configValueProvider->enableAnimations();
    Gtk2ConfigEditor::setValue(QStringLiteral("gtk-enable-animations"), enableAnimations);
    GSettingsEditor::setValue("enable-animations", enableAnimations);
    SettingsIniEditor::setValue(QStringLiteral("gtk-enable-animations"), enableAnimations);
    if (m_gsdManager) {
        m_gsdManager->enableAnimationsChanged();
    }
}

void GtkConfig::setGlobalScale() const
{
    const unsigned scaleFactor = configValueProvider->x11GlobalScaleFactor();
    GSettingsEditor::setValue("scaling-factor", scaleFactor); // For IntelliJ IDEA
}

void GtkConfig::setTextScale() const
{
    const double x11Scale = configValueProvider->x11GlobalScaleFactor();
    int x11TextDpiAbsolute = 96 * 1024 * x11Scale;
    double waylandTextScaleFactor = 1.0;

    SettingsIniEditor::setValue(QStringLiteral("gtk-xft-dpi"), x11TextDpiAbsolute);
    GSettingsEditor::setValue("text-scaling-factor", waylandTextScaleFactor);
}

void GtkConfig::setColors() const
{
    const QMap<QString, QColor> colors = configValueProvider->colors();
    CustomCssEditor::setColors(colors);

    CustomCssEditor::addGtkModule(QStringLiteral("colorreload-gtk-module"));
    CustomCssEditor::addGtkModule(QStringLiteral("menubar-hover-gtk-module"));

    if (m_gsdManager) {
        m_gsdManager->modulesChanged();
    }
}

void GtkConfig::applyColorScheme() const
{
    setColors();
    setWindowDecorationsAppearance(); // Decorations' color can depend on the current color scheme
    setDarkThemePreference();
}

void GtkConfig::applyAllSettings() const
{
    setFixed();
    setFont();
    setIconTheme();
    setSoundTheme();
    setCursorTheme();
    setCursorSize();
    setCursorBlinkRate();
    setIconsOnButtons();
    setIconsInMenus();
    setToolbarStyle();
    setScrollbarBehavior();
    setWindowDecorationsButtonsOrder();
    setColorizeAdwaita();
    setEnableAnimations();
    setGlobalScale();
    setTextScale();
}

void GtkConfig::onGlobalSettingsChange(int type, int arg) const
{
    Q_UNUSED(arg)
    // Sent once the color scheme has been applied
    constexpr int paletteChanged = 0; // KGlobalSettings::PaletteChanged
    if (type == paletteChanged) {
        KSharedConfig::openConfig()->reparseConfiguration();
        applyColorScheme();
        reloadGtkTheme();
    }
}

void GtkConfig::onPortalSettingChange(const QString &group, const QString &key) const
{
    if (m_highContrastRestoreTimer->isActive() && group == QLatin1String("org.freedesktop.appearance") && key == QLatin1String("contrast")) {
        m_highContrastRestoreTimer->stop();
        restoreHighContrast();
    }
}

void GtkConfig::onKdeglobalsSettingsChange(const KConfigGroup &group, const QByteArrayList &names) const
{
    if (group.name() == QStringLiteral("KDE")) {
        if (names.contains(QByteArrayLiteral("AnimationDurationFactor"))) {
            setEnableAnimations();
        }
        if (names.contains(QByteArrayLiteral("LookAndFeelPackage"))) {
            // update all settings, since global theme can include most of them
            applyAllSettings();
        }
        if (names.contains(QByteArrayLiteral("ShowIconsInMenuItems"))) {
            setIconsInMenus();
        }
        if (names.contains(QByteArrayLiteral("ShowIconsOnPushButtons"))) {
            setIconsOnButtons();
        }
        // ScrollbarLeftClickNavigatesByPage is now the default setting, so when it's
        // true, it won't be present, so we need to check for its absence
        if (!names.contains(QByteArrayLiteral("ScrollbarLeftClickNavigatesByPage"))) {
            setScrollbarBehavior();
        }
        if (names.contains(QByteArrayLiteral("DoubleClickInterval"))) {
            setDoubleClickInterval();
        }
        if (names.contains(QByteArrayLiteral("CursorBlinkRate"))) {
            setCursorBlinkRate();
        }
        if (names.contains(QByteArrayLiteral("ColorizeAdwaita"))) {
            setColorizeAdwaita();
        }
    } else if (group.name() == QStringLiteral("Icons")) {
        if (names.contains(QByteArrayLiteral("Theme"))) {
            setIconTheme();
        }
    } else if (group.name() == QLatin1String("Sounds")) {
        if (names.contains(QByteArrayLiteral("Theme"))) {
            setSoundTheme();
        }
        if (names.contains(QByteArrayLiteral("Enable"))) {
            setEventSoundsEnabled();
        }
    } else if (group.name() == QStringLiteral("General")) {
        if (names.contains(QByteArrayLiteral("fixed"))) {
            setFixed();
        }
        if (names.contains(QByteArrayLiteral("font"))) {
            setFont();
        }
    } else if (group.name() == QStringLiteral("KScreen")) {
        if (names.contains(QByteArrayLiteral("ScaleFactor"))) {
            setGlobalScale();
            // setTextScale() will be called in onKCMFontsSettingsChange
        }
    } else if (group.name() == QStringLiteral("Toolbar style")) {
        if (names.contains(QByteArrayLiteral("ToolButtonStyle"))) {
            setToolbarStyle();
        }
    } else if (group.name() == QStringLiteral("KDE")) {
        if (names.contains(QByteArrayLiteral("frameContrast"))) {
            setColors();
        }
    }
}

void GtkConfig::onKWinSettingsChange(const KConfigGroup &group, const QByteArrayList &names) const
{
    if (group.name() == QStringLiteral("org.kde.kdecoration2")) {
        if (names.contains(QByteArrayLiteral("ButtonsOnRight")) //
            || names.contains(QByteArrayLiteral("ButtonsOnLeft"))) {
            setWindowDecorationsButtonsOrder();
        }
        if (names.contains(QByteArrayLiteral("theme"))) {
            setWindowDecorationsAppearance();
        }
    } else if (group.name() == QStringLiteral("Xwayland")) {
        if (names.contains(QByteArrayLiteral("Scale"))) {
            setGlobalScale();
            setTextScale();
            setCursorSize();
        }
    }
}

void GtkConfig::onKCMInputSettingsChange(const KConfigGroup &group, const QByteArrayList &names) const
{
    if (group.name() == QStringLiteral("Mouse")) {
        if (names.contains("cursorTheme")) {
            setCursorTheme();
        }
        if (names.contains("cursorSize")) {
            setCursorSize();
        }
    }
}

void GtkConfig::onBreezeSettingsChange(const KConfigGroup &group, const QByteArrayList &names) const
{
    if (group.name() == QStringLiteral("Common") //
        && names.contains("OutlineCloseButton")) {
        setWindowDecorationsAppearance();
    }
}

#include "gtkconfig.moc"

#include "moc_gtkconfig.cpp"
