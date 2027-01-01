#include "raider-file-item.h"

struct _RaiderFileItem
{
    GObject parent_instance;
    GFile *file;
    gchar *name;
    gchar *path;
    gchar *warning;

    gboolean is_folder;
    double progress;
};

G_DEFINE_TYPE(RaiderFileItem, raider_file_item, G_TYPE_OBJECT)

enum
{
    PROP_0,
    PROP_PROGRESS,
    PROP_WARNING,
    N_PROPS
};

static GParamSpec *obj_properties[N_PROPS] = {
    NULL,
};

enum
{
    SIGNAL_SHRED_QUEUED,
    SIGNAL_SHRED_STARTED,
    SIGNAL_SHRED_FINISHED,

    SIGNAL_SHRED_ABORTED,
    SIGNAL_SHRED_FAILED,
    N_SIGNALS
};

static guint obj_signals[N_SIGNALS] = {0};

static void raider_file_item_get_property(GObject *object, guint property_id, GValue *value, GParamSpec *pspec)
{
    RaiderFileItem *self = RAIDER_FILE_ITEM(object);

    switch (property_id)
    {
    case PROP_PROGRESS:
        g_value_set_double(value, self->progress);
        break;
    case PROP_WARNING:
        g_value_set_string(value, self->warning);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, property_id, pspec);
        break;
    }
}

static void raider_file_item_set_property(GObject *object, guint property_id, const GValue *value, GParamSpec *pspec)
{
    RaiderFileItem *self = RAIDER_FILE_ITEM(object);

    switch (property_id)
    {
    case PROP_PROGRESS:
        self->progress = g_value_get_double(value);
        break;
    case PROP_WARNING:
        g_clear_pointer(&self->warning, g_free);
        self->warning = g_value_dup_string(value);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, property_id, pspec);
        break;
    }
}

static void raider_file_item_dispose(GObject *object)
{
    RaiderFileItem *self = RAIDER_FILE_ITEM(object);

    g_clear_object(&self->file);
    g_clear_pointer(&self->name, g_free);
    g_clear_pointer(&self->path, g_free);
    g_clear_pointer(&self->warning, g_free);

    G_OBJECT_CLASS(raider_file_item_parent_class)->dispose(object);
}

static void raider_file_item_class_init(RaiderFileItemClass *klass)
{
    GObjectClass *object_class = G_OBJECT_CLASS(klass);
    object_class->dispose = raider_file_item_dispose;
    object_class->get_property = raider_file_item_get_property;
    object_class->set_property = raider_file_item_set_property;

    obj_properties[PROP_PROGRESS] = g_param_spec_double("progress", "Progress", "Shredding progress", 0.0, 1.0, 0.0, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
    obj_properties[PROP_WARNING] = g_param_spec_string("warning", "Warning", "Warning information", NULL, G_PARAM_READWRITE);
    g_object_class_install_properties(object_class, N_PROPS, obj_properties);

    obj_signals[SIGNAL_SHRED_QUEUED] = g_signal_new("shred-queued", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 0);
    obj_signals[SIGNAL_SHRED_STARTED] = g_signal_new("shred-started", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 0);
    obj_signals[SIGNAL_SHRED_FINISHED] = g_signal_new("shred-finished", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 0);
    obj_signals[SIGNAL_SHRED_ABORTED] = g_signal_new("shred-aborted", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 0);
    obj_signals[SIGNAL_SHRED_FAILED] = g_signal_new("shred-failed", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void raider_file_item_init(RaiderFileItem *self)
{
    self->progress = 0.0;
    self->warning = NULL;
}

RaiderFileItem *raider_file_item_new(GFile *file)
{
    RaiderFileItem *self = g_object_new(RAIDER_TYPE_FILE_ITEM, NULL);

    self->file = g_object_ref(file);
    self->name = g_file_get_basename(file);
    self->path = g_file_get_path(file);

    GFileType file_type = g_file_query_file_type(file, G_FILE_QUERY_INFO_NONE, NULL);
    if (file_type == G_FILE_TYPE_DIRECTORY)
    {
        self->is_folder = TRUE;
    }
    else
    {
        self->is_folder = FALSE;
    }

    return self;
}

GFile *raider_file_item_get_file(RaiderFileItem *item)
{
    return item->file;
}

gchar *raider_file_item_get_name(RaiderFileItem *item)
{
    return item->name;
}

gchar *raider_file_item_get_path(RaiderFileItem *item)
{
    return item->path;
}

gboolean raider_file_item_is_folder(RaiderFileItem *item)
{
    return item->is_folder;
}

// Progress structure.
typedef struct
{
    RaiderFileItem *item;
    double progress;
} ProgressPayload;

static gboolean notify_raider_file_row_of_start(gpointer data)
{
    RaiderFileItem *self = RAIDER_FILE_ITEM(data);
    g_signal_emit(self, obj_signals[SIGNAL_SHRED_STARTED], 0);
    g_object_unref(self);
    return G_SOURCE_REMOVE;
}

static gboolean notify_raider_file_row_of_progress(gpointer data)
{
    ProgressPayload *payload = data;

    payload->item->progress = payload->progress;
    g_object_notify_by_pspec(G_OBJECT(payload->item), obj_properties[PROP_PROGRESS]);

    g_object_unref(payload->item);
    g_free(payload);

    return G_SOURCE_REMOVE;
}

static gboolean notify_raider_file_row_of_finish(gpointer data)
{
    RaiderFileItem *self = RAIDER_FILE_ITEM(data);

    // RaiderFileRow::on_shred_finished is called here.
    g_signal_emit(self, obj_signals[SIGNAL_SHRED_FINISHED], 0);

    g_object_unref(self);
    return G_SOURCE_REMOVE;
}

void raider_file_item_set_started_async(RaiderFileItem *self)
{
    g_main_context_invoke(NULL, notify_raider_file_row_of_start, g_object_ref(self));
}

void raider_file_item_set_progress_async(RaiderFileItem *self, double progress)
{
    ProgressPayload *payload = g_new(ProgressPayload, 1);

    payload->item = g_object_ref(self);
    payload->progress = progress;

    g_main_context_invoke(NULL, notify_raider_file_row_of_progress, payload);
}

void raider_file_item_set_finished_async(RaiderFileItem *self)
{
    g_main_context_invoke(NULL, notify_raider_file_row_of_finish, g_object_ref(self));
}
