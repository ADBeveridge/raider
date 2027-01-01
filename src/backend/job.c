#define _DEFAULT_SOURCE

#include "raider-file-item.h"
#include "utility.h"
#include <linux/magic.h>
#include <stdio.h>
#include <sys/random.h>
#include <unistd.h>

typedef struct
{
    RaiderFileItem *item;
    GCancellable *cancel;

    off_t bytes_written;
    off_t total_bytes; // Allows to track progress of shredding a whole folder.
    int last_percent;
} Job;

static bool corrupt_verify(Job *job, const char *filename, off_t file_size)
{
    // TODO: Make sure the file contains the last written data.
    return true;
}

static bool shred(Job *job, const char *filename, off_t file_size)
{
    // Check file.
    if (access(filename, W_OK) != 0)
    {
        g_printerr("Cannot write to file!\n");
        return false;
    }

    // Open file.
    FILE *fp = fopen(filename, "r+");
    if (fp == NULL)
    {
        return false;
    }

    // Fill writing buffer with random data.
    const int buf_size = 65536; // 64 KB buffer
    char buffer[buf_size];
    memset(buffer, 0, buf_size);
    getrandom(buffer, buf_size, 0);

    // Main overwriting loop
    off_t bytes_written = 0;
    while (bytes_written < file_size)
    {
        if (g_cancellable_is_cancelled(job->cancel))
        {
            fclose(fp);
            return false;
        }

        size_t remaining = (size_t)(file_size - bytes_written);
        size_t chunk = remaining < buf_size ? remaining : buf_size;

        // Obfuscates the file.
        size_t res = fwrite(buffer, sizeof(char), chunk, fp);
        if (res != chunk)
        {
            fclose(fp);
            g_printerr("Failed to write data to file.\n");
            return false;
        }

        bytes_written += chunk;
        job->bytes_written += chunk;

        int progress = (int)((job->bytes_written / job->total_bytes) * 100.0);
        if (progress >= job->last_percent + 1)
        {
            raider_file_item_set_progress_async(job->item, job->bytes_written / job->total_bytes);
            job->last_percent = progress;
        }
    }

    // Force flush and sync of new data to file.
    if (fflush(fp) != 0)
    {
        g_printerr("Failed to flush C buffer to kernel.\n");
        fclose(fp);
        return false;
    }
    if (fsync(fileno(fp)) != 0)
    {
        g_printerr("Failed to sync data to physical disk.\n");
        fclose(fp);
        return false;
    }
    fclose(fp);

    // Rename the file, and delete it.
    g_autofree char *dir = g_path_get_dirname(filename);
    g_autofree char *target = g_build_filename(dir, "000000000", NULL);
    if (rename(filename, target) != 0) // Failure to rename isn't too big of a deal really.
    {
        g_printerr("Failed to rename file!\n");
        // Just unlink the existing file.
        if (unlink(filename) != 0)
        {
            g_printerr("Failed to rename and unlink file!\n");
            return false;
        }
        return true;
    }
    if (unlink(target) != 0)
    {
        g_printerr("Failed to unlink file: %s\n", g_strerror(errno));
        return false;
    }

    return true;
}

// Shred single file.
bool corrupt_file(RaiderFileItem *item, GCancellable *cancel)
{
    // Check file.
    const char *filename = raider_file_item_get_path(item);
    if (filename == NULL)
    {
        g_printerr("No filename found!\n");
        return false;
    }

    // Get file size.
    struct stat st;
    if (lstat(filename, &st) != 0)
    {
        g_printerr("Unable to query file information!\n");
        return false;
    }
    off_t file_size = st.st_size;

    Job job = {
        .item = item,
        .cancel = cancel,
        .bytes_written = 0.0,
        .total_bytes = file_size,
        .last_percent = -1
    };

    return shred(&job, filename, file_size);
}

static bool shred_folder_recursive(Job *job, GFile *folder)
{
    GError *error = NULL;
    GFileEnumerator *enumerator = g_file_enumerate_children(folder, G_FILE_ATTRIBUTE_STANDARD_NAME "," G_FILE_ATTRIBUTE_STANDARD_TYPE "," G_FILE_ATTRIBUTE_STANDARD_SIZE, G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, job->cancel, &error);
    if (enumerator == NULL)
    {
        if (error != NULL)
        {
            g_error_free(error);
        }
        return false;
    }

    GFileInfo *info;
    while ((info = g_file_enumerator_next_file(enumerator, job->cancel, &error)) != NULL)
    {
        if (g_cancellable_is_cancelled(job->cancel))
        {
            g_object_unref(info);
            break;
        }

        GFileType type = g_file_info_get_file_type(info);
        GFile *child = g_file_enumerator_get_child(enumerator, info);

        if (type == G_FILE_TYPE_REGULAR)
        {
            char *child_path = g_file_get_path(child);
            off_t child_size = g_file_info_get_size(info);

            shred(job, child_path, child_size);

            g_free(child_path);
        }
        else if (type == G_FILE_TYPE_DIRECTORY)
        {
            bool res = shred_folder_recursive(job, child);
            if (!res)
            {
                g_printerr("Unable to shred subdirectory!\n");
            }
        }

        g_object_unref(child);
        g_object_unref(info);
    }
    g_object_unref(enumerator);

    if (error != NULL)
    {
        g_error_free(error);
    }

    if (g_cancellable_is_cancelled(job->cancel))
    {
        return false;
    }

    char *folder_path = g_file_get_path(folder);
    if (folder_path)
    {
        rmdir(folder_path); // TODO: Check folder removal status.
        g_free(folder_path);
    }

    return true;
}

bool corrupt_folder(RaiderFileItem *item, GCancellable *cancel)
{
    GFile *base_folder = raider_file_item_get_file(item);

    off_t total_size = get_folder_size_recursive(base_folder);
    if (total_size == 0)
    {
        char *folder_path = g_file_get_path(base_folder);
        if (folder_path)
        {
            rmdir(folder_path);
            g_free(folder_path);
        }
        raider_file_item_set_progress_async(item, 1.0);
        return true;
    }

    Job job = {
        .item = item,
        .cancel = cancel,
        .bytes_written = 0.0,
        .total_bytes = total_size,
        .last_percent = -1
    };

    return shred_folder_recursive(&job, base_folder);
}