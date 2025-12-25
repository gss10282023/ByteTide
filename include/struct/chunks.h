#ifndef CHUNKS_H
#define CHUNKS_H
#include <stddef.h>
#include <stdint.h>
#include "bpkg.h"

typedef struct chunk
{
	char *hash;
	uint32_t offset;
	uint32_t size;
	struct chunk *next;
} Chunk;

// Function to calculate the length of the chunk linked list
size_t chunk_list_length(Chunk *head);

// Function to convert the chunk linked list to an array
Chunk **chunk_list_to_array(Chunk *head);





// Helper function to free the chunk linked list
void free_chunk_list(Chunk *head);
#endif