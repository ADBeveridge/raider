#define _DEFAULT_SOURCE

#include "utility.h"
#include <linux/magic.h>
#include <stdio.h>
#include <unistd.h>

const char *get_warning(const char *filename)
{
    struct statfs fs_info;
    if (statfs(filename, &fs_info) != 0)
    {
        return NULL;
    }

    switch (fs_info.f_type)
    {
    case FUSE_SUPER_MAGIC:
        return "Shredding not guaranteed on userspace filesystems";

    case XFS_SUPER_MAGIC:
        return "Shredding not always guaranteed on XFS";

    case BTRFS_SUPER_MAGIC:
    case ZFS_SUPER_MAGIC:
        return "Shredding not guaranteed on a copy-on-write filesystem";

    case NFS_SUPER_MAGIC:
    case SMB_SUPER_MAGIC:
    case CIFS_SUPER_MAGIC:
    case AFS_SUPER_MAGIC:
        return "Shredding not guaranteed on a network filesystem";

    default:
        //printf("Detected Filesystem Magic: 0x%lX\n", (unsigned long)fs_info.f_type);
        return "";
    }
}

off_t get_folder_size_recursive(GFile *folder)
{
    off_t total_size = 0;
    GError *error = NULL;
    GFileEnumerator *enumerator = g_file_enumerate_children(folder, G_FILE_ATTRIBUTE_STANDARD_NAME "," G_FILE_ATTRIBUTE_STANDARD_TYPE "," G_FILE_ATTRIBUTE_STANDARD_SIZE, G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, NULL, &error);

    if (enumerator != NULL)
    {
        GFileInfo *info;
        while ((info = g_file_enumerator_next_file(enumerator, NULL, &error)) != NULL)
        {
            GFileType type = g_file_info_get_file_type(info);

            if (type == G_FILE_TYPE_REGULAR)
            {
                total_size += g_file_info_get_size(info);
            }
            else if (type == G_FILE_TYPE_DIRECTORY)
            {
                GFile *child = g_file_enumerator_get_child(enumerator, info);
                total_size += get_folder_size_recursive(child);
                g_object_unref(child);
            }
            g_object_unref(info);
        }
        g_object_unref(enumerator);
    }
    if (error != NULL)
    {
        g_error_free(error);
    }
    return total_size;
}
