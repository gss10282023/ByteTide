#ifndef SLOW_LOAD_H
#define SLOW_LOAD_H

#include <sys/types.h> // For size_t and ssize_t

// Include your custom structures and other headers if necessary
#include "../struct/bpkg.h"
#include "../preprocess/preprocess.h"

extern int pass_chunk_descriptor; // Indicates if a chunk descriptor has been encountered while reading the file

// Opens a file and returns the file descriptor
int open_file(const char *file_name);

// Returns the size of the file
size_t file_size(int fd);

// Maps the file into memory
char *map_file(int fd, size_t size);

// Processes the mapped file and returns a pointer to a bpkg_obj structure
struct bpkg_obj *process_mapped_file(char *mapped_data, size_t size);

// Handles file operations, including opening, mapping, and processing the file.
// This function acts as a wrapper, calling all the above functions.
struct bpkg_obj *handle_file_operations(const char *filename);

#endif // SLOW_LOAD_H


