#ifndef CORRUPT_UTILITY_H
#define CORRUPT_UTILITY_H

#include <stdbool.h>
#include <sys/vfs.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <gio/gio.h>

typedef enum {
    PASS_BYTES,
    PASS_RANDOM
} pass_mode;

typedef struct {
    pass_mode mode;
    uint8_t byte;
} pass;

typedef struct strategy
{
    const pass *passes;
    int pass_count;

    bool verifyWrite;
    bool obfuscateFilename;

    const char *warning;
} strategy;

strategy getStrategy(const char *filename);
bool check_file(const char *filename);
off_t get_folder_size_recursive(GFile *folder);

#endif // CORRUPT_UTILITY_H
