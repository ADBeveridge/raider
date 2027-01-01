#ifndef CORRUPT_UTILITY_H
#define CORRUPT_UTILITY_H

#include <stdbool.h>
#include <sys/vfs.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <gio/gio.h>

#ifndef ZFS_SUPER_MAGIC
#define	ZFS_SUPER_MAGIC	0x2fc12fc1
#endif

const char *get_warning(const char *filename);
off_t get_folder_size_recursive(GFile *folder);

#endif // CORRUPT_UTILITY_H
