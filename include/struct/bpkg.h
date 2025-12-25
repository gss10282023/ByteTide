#ifndef BPKG_H
#define BPKG_H
#include <stddef.h>
#include <stdint.h>
#include "hashs.h"
#include "chunks.h"

#define MAX_DESCRIPTOR 9 // The maximum number of descriptor digits is "filename:"
#define MIN_DESCRIPTOR 5 // The minimum number of descriptor digits is "size:"
#define MAX_IDENT 1024
#define MAX_FILE_NAME 256
#define HASH 64
#define LINE_NUM_BEFORE_CONSECUTIVE_READ 4

typedef struct bpkg_obj
{
	char *ident;
	char *filename;
	int tree_height;
	uint32_t size;
	uint32_t nhashes;
	Hashs *hashs;
	uint32_t nchunks;
	Chunk *chunks;
} Bpkg_obj;

// Loads the package for when a value path is given
struct bpkg_obj* bpkg_load(const char* path);

// Inserts a new hash node into the linked list of hashes in the Bpkg_obj structure
void insert_hash(Bpkg_obj *obj, const char *hash);

// Inserts a new chunk node into the linked list of chunks in the Bpkg_obj structure
void insert_chunk(Bpkg_obj *obj, const char *hash, uint32_t offset, uint32_t size);

// Searches for a chunk node in the linked list that matches the specified hash
Chunk* find_chunk_with_hash(Bpkg_obj *obj, const char *hash);

// Prints the hashes in the linked list of hashes
void print_hashs(Hashs *hash_list);

// Prints the chunks in the linked list of chunks
void print_chunks(Chunk *chunk_list);

// Prints the details of the Bpkg_obj structure
void print_bpkg_obj(Bpkg_obj *obj);

// Deallocates memory at the end of the program, ensuring it has been completely deallocated
void bpkg_obj_destroy(struct bpkg_obj* obj);

#endif
