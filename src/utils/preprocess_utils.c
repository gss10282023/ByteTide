#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <limits.h>
#include <errno.h>
#include <string.h>
#include <stdint.h>
#include "../../include/struct/bpkg.h"
#include "../../include/utils/preprocess_utils.h"


int is_hexadecimal(const char *start, const char *end)
{
    if (start == NULL || end == NULL)
    {
        return 0; // Return 0 if the input is a null pointer
    }

    while (start != end)
    {
        if (!isxdigit((unsigned char)*start))
        {
            return 0; // Return 0 if a non-hexadecimal character is found
        }
        start++;
    }

    return 1; // The string consists entirely of hexadecimal characters
}

// This function checks if the string defined by a start pointer and an end pointer
// can be interpreted as a valid uint32_t value.
int is_valid_uint32_t(const char *start, const char *end)
{
    // Return 0 if any pointer is NULL or if start is not before or at end
    if (start == NULL || end == NULL || start > end)
    {
        return 0;
    }

    // Calculate the length of the segment to be analyzed
    size_t length = end - start + 1;

    // Allocate memory for the temporary string with null terminator
    char *buffer = malloc(length + 1);
    if (buffer == NULL)
    {
        return 0; // Return 0 if memory allocation fails
    }

    // Copy the content from start to buffer and null-terminate it
    memcpy(buffer, start, length);
    buffer[length] = '\0';

    char *endptr;
    errno = 0; // Clear errno before conversion

    // Convert string to an unsigned long
    unsigned long val = strtoul(buffer, &endptr, 10);

    // Free the allocated memory to avoid memory leak
    // Check for conversion errors and validate uint32_t range

    if (*endptr != '\0' || errno == ERANGE || val > UINT32_MAX)
    {
        free(buffer);
        return 0; // Return 0 if conversion is not successful or out of range
    }
    
    free(buffer);
    return 1; // Return the converted value // The conversion was successful and within the valid range
}

// This function checks if the input uint32_t value is a power of two and returns the corresponding h value; if it's not a power of two, it returns 0
int find_h_for_power_of_two(uint64_t value)
{
    if (value == 0)
    {
        return 0; // It's not possible to find a positive integer h such that 2^(h-1) equals 0
    }

    int h = 1; // Start counting h from 1, since the smallest h in 2^(h-1) is 1
    while (value > 1)
    {
        if (value % 2 != 0)
        {
            return 0; // If value is not even during the shifting process, it's not a power of two
        }
        value >>= 1; // Right shift the value, equivalent to dividing by 2
        h++;         // Increment the value of h
    }

    return h; // Return the calculated h value
}
int count_chars(const char *start, const char *end, char target)
{
    int count = 0;
    for (const char *p = start; p <= end; p++)
    {
        if (*p == target)
        {
            count++;
        }
    }

    return count;
}
// This function checks if the range from 'start' to 'end' can be interpreted as a valid number
// of hashes that correspond to a valid height in a binary tree structure.
int is_valid_nhashes(const char *start, const char *end)
{
    // Check for NULL pointers or invalid range
    if (start == NULL || end == NULL || start > end)
    {
        return 0; // Invalid input, return 0
    }

    size_t length = end - start + 1; // Calculate length of the segment

    // Allocate memory for the temporary null-terminated string
    char *buffer = malloc(length + 1);
    if (buffer == NULL)
    {
        return 0; // Memory allocation failed, return 0
    }

    // Copy the content to buffer and null-terminate it
    memcpy(buffer, start, length);
    buffer[length] = '\0';

    // Variable to check strtoul result
    char *endptr;
    errno = 0; // Clear errno to detect conversion errors

    // Convert the buffer to an unsigned long
    unsigned long val = strtoul(buffer, &endptr, 10);

    // Free allocated memory to avoid memory leak

    // Check if conversion was successful and value is within uint32_t range
    if (*endptr != '\0' || errno == ERANGE || val > UINT32_MAX)
    {

        free(buffer);
        return 0; // Conversion failure or out of range, return 0
    }

    // Additional condition to check if the value is a valid number of hashes
    if (!find_h_for_power_of_two(val + 1) || val == 0)
    {

        free(buffer);
        return 0; // Not a valid number of hashes, return 0
    }

    free(buffer);

    return 1; // The input is a valid number of hashes
}

// This function checks if the substring defined by 'start' and 'end' pointers
// can be interpreted as a valid number that represents a valid number of chunks,
// following a specific validation rule defined by the 'find_h_for_power_of_two' function.
int is_valid_nchunks(const char *start, const char *end, Bpkg_obj *bkpg_obj)
{
    // Validate input pointers to ensure they are not NULL and 'start' is before 'end'
    if (start == NULL || end == NULL || start > end || bkpg_obj == NULL)
    {
        return 0; // Return 0 if input is invalid
    }

    // Calculate the length of the segment to be processed
    size_t length = end - start + 1;

    // Allocate memory for the null-terminated string
    char *buffer = malloc(length + 1);
    if (!buffer)
    {
   //     fprintf(stderr, "Memory allocation failed.\n");
        return 0; // Return 0 if memory allocation fails
    }

    // Copy the content from 'start' to 'buffer' and null-terminate it
    memcpy(buffer, start, length);
    buffer[length] = '\0';

    // Prepare to convert the string to an unsigned long
    char *endptr;
    errno = 0;
    unsigned long val = strtoul(buffer, &endptr, 10);

    // Free the allocated memory immediately after its use

    // Check for conversion errors or if the value is out of the uint32_t range
    if (*endptr != '\0' || errno == ERANGE || val > UINT32_MAX)
    {
        free(buffer);
        return 0; // Return 0 if conversion is unsuccessful or out of range
    }

    // Check if the converted value meets the criteria defined by the validation function
    int result = find_h_for_power_of_two(val);
    int tree_height = bkpg_obj->tree_height;
    if (result != tree_height)
    {
        free(buffer);
        return 0;
    }

    free(buffer);

    return result; // Return the result of the validation function
}

int is_valid_chunk(const char *start, const char *end, Bpkg_obj *bkpg_obj)
{
    char *segement_end;
    int count = 0;
 

    if (start == NULL || end == NULL || bkpg_obj == NULL)
    {
        return 0; // Return 0 if any pointer is null
    }
    if (count_chars(start, end, ',') != 2)
    {
        return 0;
    }

    while ((segement_end = memchr(start, ',', end + 1 - start)) != NULL)
    {
        ++count;
        switch (count)
        {
        case 1:
            if (is_hexadecimal(start, segement_end - 1) && (segement_end - start) == HASH)
            {
                start = segement_end+1;
                break;
            }
            else
            {
                return 0;
            }

        case 2:
            if (is_valid_uint32_t(start, segement_end - 1))
            {
                start = segement_end+1;
                break;
            }
            else
            {
                //printf("%d\n",is_valid_uint32_t(start, segement_end - 1));
                //printf("Line(：%u): %.*s\n", line_length, (int)(segement_end - start), start);
                return 0;
            }
        }
    }

    if (start <= end)
    {
        if (is_valid_uint32_t(start, end))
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

// This function checks if the string defined by a start pointer and an end pointer
// is a valid filename, which must have a .data suffix and must not include a path
int is_valid_filename(const char *start, const char *end)
{

   // uint32_t line_length = end + 1 - start;

    if (start == NULL || end == NULL)
    {
        return 0; // Return 0 if any pointer is null
    }

    // // Check for path separators without copying string
    // for (const char *ptr = start; ptr != end; ptr++)
    // {
    //     if (*ptr == '/' || *ptr == '\\')
    //     {
    //         return 0; // Return 0 if path separators are included
    //     }
    // }

    // Check if the suffix is .data
    // const char *suffix = ".data";
    // size_t suffix_length = strlen(suffix);
    // if ((line_length < suffix_length) || (line_length == suffix_length))
    // {
    //     return 0; // Return 0 if the filename is too short to contain the suffix
    // }

    // // Compare the suffix
    // if (strncmp(end - suffix_length + 1, suffix, suffix_length) != 0)
    // {
    //     return 0; // Return 0 if the suffix doesn't match
    // }

    return 1; // The filename is valid
}




// Removes the newline character from the end of a string if it exists.
void trim_newline(char *str)
{
    int len = strlen(str); // Get the length of the string.
    if (len > 0 && str[len - 1] == '\n')
    {
        str[len - 1] = '\0'; // Replace the newline character with a null terminator.
    }
}


