#ifndef PREPROCESS_H
#define PREPROCESS_H

#include <stdint.h>
#include <stdlib.h>
#include "../struct/bpkg.h"  // Include this header for Bpkg_obj definition
#include "../chk/pkgchk.h"



// Function prototypes
int pre_process(char *line_start, char *line_end, int line_num, int *consecutive_lines_to_read, Bpkg_obj *bpkg_obj);
int validate_ident(char *start, char *end, uint32_t line_length);
int validate_file_name(char *start, char *end, uint32_t line_length);
int validate_size(char *start, char *end, uint32_t line_length);
int validate_nhashes(char *start, char *end, uint32_t line_length);
int validate_hash(char *start, char *end, uint32_t line_length);
int validate_hash_descriptor(char *start, char *end, uint32_t line_length);
int validate_chunk_descriptor(char *start, char *end, uint32_t line_length);
int validate_nchunks(char *start, char *end, uint32_t line_length, Bpkg_obj *bpkg_obj);
int validate_chunks(char *start, char *end, uint32_t line_length, Bpkg_obj *bpkg_obj);
int parse_and_insert_chunk(const char *start, const char *end, Bpkg_obj *obj);





#endif
