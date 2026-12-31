#ifndef CORRUPT_UTILITY_H
#define CORRUPT_UTILITY_H

#include <stdbool.h>
#include <sys/vfs.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <gio/gio.h>

const char *get_warning(const char *filename);
bool check_file(const char *filename);
off_t get_folder_size_recursive(GFile *folder);

#endif // CORRUPT_UTILITY_H
