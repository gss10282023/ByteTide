#ifndef CONFIG_H
#define CONFIG_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
#include <limits.h>
#include "../struct/bpkg.h"


#ifndef PATH_MAX
#define PATH_MAX 4096
#endif


#ifndef NAME_MAX
#define NAME_MAX 255
#endif


#ifdef NAME_MAX
#define NAME_MAX 255
#endif

#define MAX_LINE_LENGTH 5520
#define EXIT_CODE_DIR 3
#define EXIT_CODE_PEERS 4
#define EXIT_CODE_PORT 5
#define MAX_COMMAND_LENGTH

typedef struct
{
    char directory[PATH_MAX];
    int max_peers;
    uint16_t port;
} Config;


void parse_config(const char *filename, Config *config);
void create_directory(const char *path);
void set_filename_with_directory(Bpkg_obj *bpkg_obj, Config *config);
void create_file_if_not_exists(const char *path, size_t size);


#endif // CONFIG_H