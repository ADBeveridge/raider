/* raider-file-row.c
 *
 * Copyright 2022 Alan Beveridge
 *
 * raider is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * raider is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "raider-file-row.h"
#include "backend/raider-file-item.h"
#include "raider-progress-info-popover.h"
#include "raider-progress-paintable.h"
#include "raider-window.h"
#include <adwaita.h>
#include <glib/gi18n.h>
#include <gtk/gtk.h>

struct _RaiderFileRow
{
    AdwActionRow parent;

    GtkRevealer *remove_revealer;
    GtkButton *remove_button;

    GtkWidget *warning_button;
    GtkWidget *warning_popover;
    GtkWidget *warning_label;

    GtkRevealer *spinner_revealer;

    GtkRevealer *progress_revealer;
    GtkButton *progress_button;
    RaiderProgressInfoPopover *progress_popover;
    GdkPaintable *progress_paintable;
    GtkWidget *progress_paintable_image;

    RaiderFileItem *bound_item;
};

G_DEFINE_TYPE(RaiderFileRow, raider_file_row, ADW_TYPE_ACTION_ROW)

static void on_shred_queued(RaiderFileItem *item, gpointer user_data);
static void on_shred_started(RaiderFileItem *item, gpointer user_data);
static void on_shred_finished(RaiderFileItem *item, gpointer user_data);
static void on_shred_canceled(RaiderFileItem *item, gpointer user_data);

void raider_file_row_close(GtkWidget *window, gpointer data);

static void raider_file_row_dispose(GObject *obj)
{
    RaiderFileRow *row = RAIDER_FILE_ROW(obj);

    gtk_widget_unparent(GTK_WIDGET(row->progress_popover));
    gtk_widget_unparent(GTK_WIDGET(row->warning_popover));

    // Clear image reference to paintable, and destroy our reference.
    gtk_image_set_from_paintable(GTK_IMAGE(row->progress_paintable_image), NULL);
    g_object_unref(row->progress_paintable);

    G_OBJECT_CLASS(raider_file_row_parent_class)->dispose(obj);
}

static void raider_file_row_init(RaiderFileRow *row)
{
    gtk_widget_init_template(GTK_WIDGET(row));

    row->warning_popover = gtk_popover_new();
    gtk_widget_set_parent(GTK_WIDGET(row->warning_popover), GTK_WIDGET(row->warning_button));
    row->warning_label = gtk_label_new(NULL);
    gtk_popover_set_child(GTK_POPOVER(row->warning_popover), GTK_WIDGET(row->warning_label));
    g_signal_connect_swapped(row->warning_button, "clicked", G_CALLBACK(gtk_popover_popup), row->warning_popover);

    row->progress_popover = raider_progress_info_popover_new();
    gtk_widget_set_parent(GTK_WIDGET(row->progress_popover), GTK_WIDGET(row->progress_button));

    g_signal_connect_swapped(row->progress_button, "clicked", G_CALLBACK(gtk_popover_popup), row->progress_popover);
    g_signal_connect(row->remove_button, "clicked", G_CALLBACK(raider_file_row_close), row);

    row->progress_paintable = raider_progress_paintable_new(GTK_WIDGET(row->progress_button));
    row->progress_paintable_image = gtk_image_new_from_paintable(row->progress_paintable);
    gtk_button_set_child(row->progress_button, row->progress_paintable_image);
}

static void raider_file_row_class_init(RaiderFileRowClass *klass)
{
    G_OBJECT_CLASS(klass)->dispose = raider_file_row_dispose; /* Override. */

    gtk_widget_class_set_template_from_resource(GTK_WIDGET_CLASS(klass), "/com/github/ADBeveridge/Raider/raider-file-row.ui");
    gtk_widget_class_bind_template_child(GTK_WIDGET_CLASS(klass), RaiderFileRow, progress_button);
    gtk_widget_class_bind_template_child(GTK_WIDGET_CLASS(klass), RaiderFileRow, remove_button);
    gtk_widget_class_bind_template_child(GTK_WIDGET_CLASS(klass), RaiderFileRow, warning_button);

    gtk_widget_class_bind_template_child(GTK_WIDGET_CLASS(klass), RaiderFileRow, remove_revealer);
    gtk_widget_class_bind_template_child(GTK_WIDGET_CLASS(klass), RaiderFileRow, spinner_revealer);
    gtk_widget_class_bind_template_child(GTK_WIDGET_CLASS(klass), RaiderFileRow, progress_revealer);

}

void raider_file_row_bind_item(RaiderFileRow *self, RaiderFileItem *item)
{
    if (self->bound_item)
    {
        g_object_unref(self->bound_item);
    }
    self->bound_item = g_object_ref(item);

    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(self), raider_file_item_get_name(item));
    adw_action_row_set_subtitle(ADW_ACTION_ROW(self), raider_file_item_get_path(item));

    char *s = raider_file_item_get_warning(item);
    if (s != NULL && s[0] != '\0')
    {
        gtk_widget_set_visible(GTK_WIDGET(self->warning_button), TRUE);
        gtk_label_set_text(GTK_LABEL(self->warning_label), raider_file_item_get_warning(item));
    }
    else
    {
        gtk_widget_set_visible(GTK_WIDGET(self->warning_button), FALSE);
    }
    

    g_object_bind_property(item, "progress", self->progress_paintable, "progress", G_BINDING_SYNC_CREATE);
    g_object_bind_property(item, "progress", self->progress_popover, "progress", G_BINDING_SYNC_CREATE);

    g_signal_connect_object(item, "shred-queued", G_CALLBACK(on_shred_queued), self, 0);
    g_signal_connect_object(item, "shred-started", G_CALLBACK(on_shred_started), self, 0);
    g_signal_connect_object(item, "shred-finished", G_CALLBACK(on_shred_finished), self, 0);
    g_signal_connect_object(item, "shred-aborted", G_CALLBACK(on_shred_canceled), self, 0);
}

// Remove file row.
void raider_file_row_close(GtkWidget *widget, gpointer data)
{
    RaiderFileRow *row = RAIDER_FILE_ROW(data);

    // Find the main window
    RaiderWindow *window = RAIDER_WINDOW(gtk_widget_get_root(GTK_WIDGET(row)));

    if (row->bound_item != NULL)
    {
        raider_window_close_file(row->bound_item, window);
    }
}

void raider_file_row_set_warning(RaiderFileRow *row, const char *label)
{
    gtk_label_set_text(GTK_LABEL(row->warning_label), label);
}

static void on_shred_queued(RaiderFileItem *item, gpointer user_data)
{
    RaiderFileRow *self = RAIDER_FILE_ROW(user_data);

    gtk_revealer_set_reveal_child(self->remove_revealer, FALSE);
    gtk_revealer_set_reveal_child(self->spinner_revealer, TRUE);
    gtk_revealer_set_reveal_child(self->progress_revealer, FALSE);
}

static void on_shred_started(RaiderFileItem *item, gpointer user_data)
{
    RaiderFileRow *self = RAIDER_FILE_ROW(user_data);

    gtk_revealer_set_reveal_child(self->remove_revealer, FALSE);
    gtk_revealer_set_reveal_child(self->spinner_revealer, FALSE);
    gtk_revealer_set_reveal_child(self->progress_revealer, TRUE);
}

static void on_shred_finished(RaiderFileItem *item, gpointer user_data)
{
    raider_file_row_close(NULL, GTK_WIDGET(user_data));
}

static void on_shred_canceled(RaiderFileItem *item, gpointer user_data)
{
    RaiderFileRow *self = RAIDER_FILE_ROW(user_data);

    gtk_revealer_set_reveal_child(self->remove_revealer, TRUE);
    gtk_revealer_set_reveal_child(self->spinner_revealer, FALSE);
    gtk_revealer_set_reveal_child(self->progress_revealer, FALSE);
}

RaiderFileRow *raider_file_row_new()
{
    RaiderFileRow *row = g_object_new(RAIDER_TYPE_FILE_ROW, NULL);
    return row;
}

