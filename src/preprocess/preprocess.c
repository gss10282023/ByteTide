#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <pthread.h>
#include <stdlib.h>

#include "../../include/struct/bpkg.h"
#include "../../include/utils/preprocess_utils.h"
#include "../../include/preprocess/preprocess.h"
#include "../../include/io/slow_load.h"

int pre_process(char *line_start, char *line_end, int line_num, int *consecutive_lines_to_read, Bpkg_obj *bpkg_obj)
{

    char *copy_string = NULL;
    uint32_t line_length = line_end - line_start;
    // Used to remember read line of "chunks:"
    char *endptr;
    unsigned long val = 0;


    if (line_length > (MAX_DESCRIPTOR + MAX_IDENT))
        return 0; // This is the situation of maximum characters in one line
    if (line_length < (MIN_DESCRIPTOR))
        return 0;

    switch (line_num)
    {

    case 1:
        if (!validate_ident(line_start, line_end, line_length))
        {
            return 0;
        }
        

        line_start = line_start + strlen("ident:");
        line_length = line_length - strlen("ident:");
        copy_string = malloc(line_length + 1);
  
        if (!copy_string)
        {
           fprintf(stderr, "Memory allocation failed.\n");
            return 0;
        }
        memcpy(copy_string, line_start, line_length);
        copy_string[line_length] = '\0';
        if (bpkg_obj->ident)
        {
            free(bpkg_obj->ident);
        }
        bpkg_obj->ident = copy_string;
        return 1;
        break;

    case 2:
        if (!validate_file_name(line_start, line_end, line_length))
        {
            return 0;
        }
        line_start = line_start + strlen("filename:");
        line_length = line_length - strlen("filename:");
        copy_string = malloc(line_length + 1);
        if (!copy_string)
        {
           fprintf(stderr, "Memory allocation failed.\n");
            return 0;
        }
        memcpy(copy_string, line_start, line_length);
        copy_string[line_length] = '\0';
        if (bpkg_obj->filename)
        {
            free(bpkg_obj->filename);
        }
        bpkg_obj->filename = copy_string;
        return 1;
        break;

    case 3:
        if (!validate_size(line_start, line_end, line_length))
        {
            return 0;
        }
        line_start = line_start + strlen("size:");
        line_length = line_length - strlen("size:");
        copy_string = malloc(line_length + 1);
        if (!copy_string)
        {
           fprintf(stderr, "Memory allocation failed.\n");
            return 0;
        }

        memcpy(copy_string, line_start, line_length);
        copy_string[line_length] = '\0';

        errno = 0;                               // Used to check for conversion errors
        val = strtoul(copy_string, &endptr, 10); // Try to convert the string to unsigned long

        // Check if the conversion was successful and the value is within uint32_t range
        if (*endptr != '\0' || errno == ERANGE || val > UINT32_MAX)
        {
            free(copy_string);
            return 0; // Return 0 if there is a conversion failure, range error, or the value exceeds the maximum range of uint32_t
        }

        bpkg_obj->size = val;
        free(copy_string);
        return 1;
        break;

    case 4:
        if (!validate_nhashes(line_start, line_end, line_length))
            return 0;

        line_start = line_start + strlen("nhashes:");
        line_length = line_length - strlen("nhashes:");
        copy_string = malloc(line_length + 1);
        if (!copy_string)
        {
           fprintf(stderr, "Memory allocation failed.\n");
            return 0;
        }
        memcpy(copy_string, line_start, line_length);
        copy_string[line_length] = '\0';

        errno = 0;                               // Used to check for conversion errors
        val = strtoul(copy_string, &endptr, 10); // Try to convert the string to unsigned long

        // Check if the conversion was successful and the value is within uint32_t range
        if (*endptr != '\0' || errno == ERANGE || val > UINT32_MAX)
        {
            free(copy_string);
            return 0; // Return 0 if there is a conversion failure, range error, or the value exceeds the maximum range of uint32_t
        }

        bpkg_obj->nhashes = val;
        bpkg_obj->nchunks = 0; // prepare for detect chunks（0 represents nchunks hasn't been read）
        bpkg_obj->tree_height = find_h_for_power_of_two(val + 1);
        *consecutive_lines_to_read = val;
        free(copy_string);
        return 1;

    case 5:
        if (!validate_hash_descriptor(line_start, line_end, line_length))
        {
            return 0;
        }
        return 1;
    }


//The rest is to detect the format from the beginning of the sixth line
    if ((*consecutive_lines_to_read > 0) && (bpkg_obj->nchunks == 0))
    {
        if (!validate_hash(line_start, line_end, line_length))
        {
            return 0;
        }
        *consecutive_lines_to_read = *consecutive_lines_to_read - 1;
        line_start = line_start + strlen("\t");
        line_length = line_length - strlen("\t");
        copy_string = malloc(line_length + 1);
        if (!copy_string)
        {
           fprintf(stderr, "Memory allocation failed.\n");
            return 0;
        }
        memcpy(copy_string, line_start, line_length);
        copy_string[line_length] = '\0';

        insert_hash(bpkg_obj, copy_string);
        free(copy_string);

        return 1;
    }

    if (*consecutive_lines_to_read == 0 && (bpkg_obj->nchunks == 0))
    {
        if (!validate_nchunks(line_start, line_end, line_length, bpkg_obj))
        {

            return 0;
        }

        line_start = line_start + strlen("nchunks:");
        line_length = line_length - strlen("nchunks:");
        copy_string = malloc(line_length + 1);
        if (!copy_string)
        {
           fprintf(stderr, "Memory allocation failed.\n");
            return 0;
        }
        memcpy(copy_string, line_start, line_length);
        copy_string[line_length] = '\0';

        char *endptr;
        errno = 0;                                             // Used to check for conversion errors
        unsigned long val = strtoul(copy_string, &endptr, 10); // Try to convert the string to unsigned long

        // Check if the conversion was successful and the value is within uint32_t range
        if (*endptr != '\0' || errno == ERANGE || val > UINT32_MAX)
        {
            free(copy_string);
            return 0; // Return 0 if there is a conversion failure, range error, or the value exceeds the maximum range of uint32_t
        }

        bpkg_obj->nchunks = val;
        *consecutive_lines_to_read = val;
        free(copy_string);

        return 1;
    }
    else if (*consecutive_lines_to_read > 0 && (bpkg_obj->nchunks > 0) && pass_chunk_descriptor == 0)
    {
        if (!validate_chunk_descriptor(line_start, line_end, line_length))
        {

            return 0;
        }
        pass_chunk_descriptor = 1;


        return 1;
    }
    else if (*consecutive_lines_to_read > 0 && (bpkg_obj->nchunks > 0) && pass_chunk_descriptor == 1)
    {
        if (validate_chunks(line_start, line_end, line_length, bpkg_obj))
        {
            *consecutive_lines_to_read = *consecutive_lines_to_read - 1;

            if (parse_and_insert_chunk(line_start, line_end, bpkg_obj))
            {

                return 1;
            }
            else
            {

                return 0;
            }

        }
        else
        {
            return 0;
        }
       
    }

    return 0;
}

int validate_ident(char *start, char *end, uint32_t line_length)
{
    

    if (strncmp(start, "ident:", sizeof("ident:") - 1) != 0)
    {

        return 0;
    }
    start = start + strlen("ident:");
    line_length = line_length - strlen("ident:");

    if (0 < line_length && line_length <= MAX_IDENT && is_hexadecimal(start, end - 1))
    {
        return 1;
    }
    else
    {
        return 0;
    }
}

int validate_file_name(char *start, char *end, uint32_t line_length)
{
    if (strncmp(start, "filename:", sizeof("filename:") - 1) == 0)
    {
        start = start + strlen("filename:");
        line_length = line_length - strlen("filename:");

        if (0 < line_length && line_length <= 256 && is_valid_filename(start, end - 1))
        {
   
            return 1;
        }
        else
        {
            return 0;
        }
    }
    else
    {
        return 0;
    }
}

int validate_size(char *start, char *end, uint32_t line_length)
{

    if (strncmp(start, "size:", sizeof("size:") - 1) == 0)
    {
        start = start + strlen("size:");
        line_length = line_length - strlen("size:");
        if (0 < line_length && is_valid_uint32_t(start, end - 1))
        {
            return 1;
        }
        else
        {
            return 0;
        }
    }
    else
    {
        return 0;
    }
}

int validate_nhashes(char *start, char *end, uint32_t line_length)
{
    if (strncmp(start, "nhashes:", sizeof("nhashes:") - 1) == 0)
    {
        start = start + strlen("nhashes:");
        line_length = line_length - strlen("nhashes:");
        if (0 < line_length && is_valid_nhashes(start, end - 1))
        {
            return 1;
        }
        else
        {
            return 0;
        }
    }
    else
    {
        return 0;
    }
}

int validate_hash_descriptor(char *start, char *end, uint32_t line_length)
{
    if (strncmp(start, "hashes:", sizeof("hashes:") - 1) == 0)
    {
        start = start + strlen("hashes:");
        line_length = line_length - strlen("hashes:");
        if (line_length == 0)
        {

            return 1;
        }
        else
        {
            return 0;
        }
    }
    else
    {
        return 0;
    }
}

int validate_chunk_descriptor(char *start, char *end, uint32_t line_length)
{
    if (strncmp(start, "chunks:", sizeof("chunks:") - 1) == 0)
    {
        start = start + strlen("chunks:");
        line_length = line_length - strlen("chunks:");
        if (line_length == 0)
        {
            return 1;
        }
        else
        {
            return 0;
        }
    }
    else
    {
        return 0;
    }
}

int validate_hash(char *start, char *end, uint32_t line_length)
{
    if (strncmp(start, "\t", 1) == 0)
    {
        start = start + strlen("\t");
        line_length = line_length - strlen("\t");
        if (line_length == HASH && is_hexadecimal(start, end - 1))
        {
            return 1;
        }
        else
        {
            return 0;
        }
    }
    else
    {
        return 0;
    }
}

int validate_nchunks(char *start, char *end, uint32_t line_length, Bpkg_obj *bpkg_obj)
{
    if (strncmp(start, "nchunks:", sizeof("nchunks:") - 1) == 0)
    {
        start = start + strlen("nchunks:");
        line_length = line_length - strlen("nchunks:");
 
        if (0 < line_length && is_valid_nchunks(start, end - 1, bpkg_obj))
        {
            return 1;
        }
        else
        {
            return 0;
        }
    }
    else
    {
        return 0;
    }
}

// This function validates data chunks separated by commas and beginning with a tab character.
int validate_chunks(char *start, char *end, uint32_t line_length, Bpkg_obj *bpkg_obj)
{

    // Validate that the input starts with a tab character
    if (strncmp(start, "\t", 1) != 0)
    {
        return 0; // Early return if the initial character is not a tab
    }

    start += strlen("\t");       // Move past the tab character
    line_length -= strlen("\t"); // Adjust the line length
    if (line_length > HASH && is_valid_chunk(start, end - 1, bpkg_obj))
    {
        return 1;
    }
    else
    {
        return 0;
    }
}

// Function to parse and insert a data chunk
int parse_and_insert_chunk(const char *start, const char *end, Bpkg_obj *obj)
{
    if (start == NULL || end == NULL || start >= end)
    {
        return 0; // Validate input pointers
    }

    // Validate that the input starts with a tab character
    if (strncmp(start, "\t", 1) != 0)
        return 0; // Early return if the initial character is not a tab

    start += strlen("\t"); // Move past the tab character

    const char *segment_start = start;
    const char *segment_end;
    int segment_index = 0;

    char hash[HASH + 1]; // Hash is 64 characters, one extra for null terminator
    uint32_t offset = 0;
    uint32_t size = 0;

    // Iterate through the string, splitting by commas
    for (const char *p = start; p <= end; p++)
    {
        if (*p == ',' || p == end)
        {
            segment_end = p;

            switch (segment_index)
            {
            case 0: // First segment: 64-character hash
                if (segment_end - segment_start != HASH)
                    return 0; // Verify the length of the hash

                strncpy(hash, segment_start, HASH);
                hash[HASH] = '\0'; // Ensure null termination
                break;
            case 1: // Second segment: uint32_t data offset
                offset = strtoul(segment_start, NULL, 10);
                break;
            case 2: // Third segment: uint32_t data size
                size = strtoul(segment_start, NULL, 10);
                break;
            }

            segment_start = p + 1; // Update start to the next character
            segment_index++;
        }
    }

    // Ensure that there are exactly three segments
    if (segment_index != 3)
        return 0;

    if (offset > obj->size)
    {
        return 0;
    }

    if ((offset + size) > obj->size)
    {
        return 0;
    }
    if (size == 0)
    {

        return 0;
    }

    insert_chunk(obj, hash, offset, size);
    return 1;
}
