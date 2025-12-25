#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include "../../include/common/pkgmain_common.h"

int pass_chunk_descriptor = 0;

// Function to open a file and return the file descriptor
int open_file(const char *file_name)
{
    int fd = open(file_name, O_RDONLY);
    if (fd == -1)
    {
        // Print error message if the file cannot be opened
        fprintf(stderr, "Cannot open file\n");
    }
    return fd;
}

// Function to get the size of the file
size_t file_size(int fd)
{
    struct stat file_stat;
    if (fstat(fd, &file_stat) == -1)
    {
        // Print error message if file size cannot be obtained
        perror("Cannot get file size");
        close(fd);
        return 0; // Return 0 to indicate error
    }
    return file_stat.st_size;
}

// Function to memory-map the file
char *map_file(int fd, size_t size)
{
    char *mapped_data = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (mapped_data == MAP_FAILED)
    {
        // Print error message if mmap fails
        perror("mmap failed");
        close(fd);
        return NULL; // Return NULL to indicate error
    }

    return mapped_data;
}

// Function to process the mapped file
struct bpkg_obj *process_mapped_file(char *mapped_data, size_t size)
{
    char *line_start = mapped_data;
    char *line_end;
    size_t line_num = 0;
    int consecutive_lines_to_read = 0;

    Bpkg_obj *bpkg_obj = (Bpkg_obj *)malloc(sizeof(Bpkg_obj));
    if (bpkg_obj == NULL)
    {
        fprintf(stderr, "Memory allocation failed\n");

        return NULL;
    }
    else
    {
        bpkg_obj->ident = NULL;
        bpkg_obj->filename = NULL;
        bpkg_obj->tree_height = 0;
        bpkg_obj->size = 0;
        bpkg_obj->nhashes = 0;
        bpkg_obj->hashs = NULL;
        bpkg_obj->nchunks = 0;
        bpkg_obj->chunks = NULL;
    }

    // Loop through each line in the mapped memory
    while ((line_end = memchr(line_start, '\n', mapped_data + size - line_start)) != NULL)
    {

        line_num++;

        if (pre_process(line_start, line_end, line_num, &consecutive_lines_to_read, bpkg_obj))
        {
            line_start = line_end + 1; // Move to the next line
        }
        else
        {

            bpkg_obj_destroy(bpkg_obj);
            munmap(mapped_data, size);

            return NULL;
        }
    }

    // Handle the last line if it doesn't end with a newline character
    if (line_start < mapped_data + size)
    {

        line_num++;
        line_end = mapped_data + size; // Set line_end to the end of the data
        // Append '\n' by copying to a new buffer if pre_process needs a newline at end
        char *last_line = malloc(line_end - line_start + 2); // Extra space for '\n' and '\0'
        if (last_line == NULL)
        {
            fprintf(stderr, "Memory allocation failed for the last line\n");
            bpkg_obj_destroy(bpkg_obj);
            munmap(mapped_data, size);

            return NULL;
        }
        memcpy(last_line, line_start, line_end - line_start);
        last_line[line_end - line_start] = '\n';     // Add newline
        last_line[line_end - line_start + 1] = '\0'; // Null-terminate the string

        if (!pre_process(last_line, last_line + (line_end - line_start), line_num, &consecutive_lines_to_read, bpkg_obj))
        {

            free(last_line);
            bpkg_obj_destroy(bpkg_obj);
            munmap(mapped_data, size);

            return NULL;
        }
        free(last_line);
    }

    // This situation indicates the data in .bkpg is not enough for the bpkg object
    if (consecutive_lines_to_read > 0)
    {

        bpkg_obj_destroy(bpkg_obj);
        munmap(mapped_data, size);

        return NULL;
    }

    //  Unmap the memory and close the file descriptor
    munmap(mapped_data, size);

    return bpkg_obj;
}

struct bpkg_obj *handle_file_operations(const char *file_path)
{
    struct bpkg_obj *obj = NULL;

    if (access(file_path, F_OK) != 0)
    {
        return NULL;
    }

    int fd = open_file(file_path);
    if (fd == -1)
    {

        return NULL;
    } // Check if the file was successfully opened

    size_t size = file_size(fd);
    if (size == 0)
    {

        return NULL;
    } // Check if the file size was obtained successfully

    char *mapped_data = map_file(fd, size);
    if (mapped_data == NULL)
    {

        return NULL;
    } // Check if the memory mapping was successful

    obj = process_mapped_file(mapped_data, size);
    close(fd); // Ensure the file descriptor is closed
    pass_chunk_descriptor = 0;
    return obj;
}
