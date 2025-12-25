// Filename: preprocess_utils.h


#ifndef PREPROCESS_UTILS
#define PREPROCESS_UTILS

#include <stdint.h> // For uint32_t
#include "../struct/bpkg.h"




// Checks if the string consists entirely of hexadecimal characters
int is_hexadecimal(const char *start, const char *end);

// Checks if the string can be interpreted as a valid uint32_t value
int is_valid_uint32_t(const char *start, const char *end);

// Checks if the input uint32_t value is a power of two and returns the corresponding h value
int find_h_for_power_of_two(uint64_t value);

// Calculates the number of characters in a string
int count_chars(const char *start, const char *end, char target);

int is_valid_nhashes(const char *start, const char *end);

int is_valid_nchunks(const char *start, const char *end, Bpkg_obj* bkpg_obj);

int is_valid_chunk(const char *start, const char *end, Bpkg_obj *bkpg_obj);

// Checks if the string is a valid filename
int is_valid_filename(const char *start, const char *end);

// Removes the newline character from the end of a string if it exists
void trim_newline(char *str);




#endif 
