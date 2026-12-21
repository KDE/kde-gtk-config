/*
 * SPDX-FileCopyrightText: 2020 Carson Black <uhhadd@gmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#include <gdk/gdk.h>
#include <gio/gio.h>
#include <glib.h>
#include <gmodule.h>
#include <gtk/gtk.h>

gchar *path;
GFile *file;
GFileMonitor *mon;
GtkCssProvider *provider;

void remove_provider()
{
    GdkScreen *screen = gdk_screen_get_default();
    if (provider != NULL && screen != NULL) {
        gtk_style_context_remove_provider_for_screen(screen, GTK_STYLE_PROVIDER(provider));
    }
    g_clear_object(&provider);
}

void reload_colours()
{
    remove_provider();
    provider = gtk_css_provider_new();
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(),
        GTK_STYLE_PROVIDER (provider),
        GTK_STYLE_PROVIDER_PRIORITY_USER+1
    );
    gtk_css_provider_load_from_file(
        provider,
        file,
        NULL
    );
}

__attribute__((visibility("default"))) void gtk_module_init(gint *argc, gchar ***argv[]) {
    path = g_strconcat(g_get_user_config_dir(), "/gtk-3.0/colors.css", NULL);
    file = g_file_new_for_path(path);

    mon = g_file_monitor_file(
        file,
        G_FILE_MONITOR_NONE,
        NULL,
        NULL
    );

    g_signal_connect(mon, "changed", G_CALLBACK(reload_colours), NULL);
}

__attribute__((visibility("default"))) void g_module_unload(GModule *module)
{
    g_signal_handlers_disconnect_by_func(mon, (gpointer)reload_colours, NULL);
    g_clear_object(&mon);
    g_clear_object(&file);
    g_clear_pointer(&path, g_free);
    remove_provider();
}
