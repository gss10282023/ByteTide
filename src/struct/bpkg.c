#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include "../../include/struct/bpkg.h"



//Inserts a new hash node into the linked list of hashes in the Bpkg_obj structure.
void insert_hash(Bpkg_obj *obj, const char *hash)
{
    // Allocate memory for a new hash node
    Hashs *new_hash = malloc(sizeof(Hashs));
    if (new_hash == NULL)
    {
       fprintf(stderr, "Memory allocation failed\n");
        return; // Return immediately if memory allocation fails
    }

    // Allocate memory for the hash string
    new_hash->hash = malloc(strlen(hash) + 1);
    if (new_hash->hash == NULL)
    {
      fprintf(stderr, "Memory allocation failed for hash string\n");
        free(new_hash); // Free previously allocated node memory on failure
        return;
    }
    strcpy(new_hash->hash, hash); // Copy the string content
    new_hash->next = NULL;

    // Insert the new node into the linked list
    if (obj->hashs == NULL)
    {
        obj->hashs = new_hash; // Set new node as the head if list is empty
    }
    else
    {
        Hashs *current = obj->hashs;
        while (current->next != NULL)
        {
            current = current->next; // Traverse to the end of the list
        }
        current->next = new_hash; // Append the new node at the end
    }
}



//Inserts a new chunk node into the linked list of chunks in the Bpkg_obj structure.
void insert_chunk(Bpkg_obj *obj, const char *hash, uint32_t offset, uint32_t size)
{
    // Allocate memory for a new chunk node
    Chunk *new_chunk = malloc(sizeof(Chunk));
    if (new_chunk == NULL)
    {
        fprintf(stderr, "Memory allocation failed\n");
        return; // Return immediately if memory allocation fails
    }

    // Allocate memory for the hash string
    new_chunk->hash = malloc(strlen(hash) + 1);
    if (new_chunk->hash == NULL)
    {
      fprintf(stderr, "Memory allocation failed for hash string\n");
        free(new_chunk); // Free previously allocated chunk memory on failure
        return;
    }
    strcpy(new_chunk->hash, hash); // Copy the hash string into the new memory
    new_chunk->offset = offset;    // Set offset
    new_chunk->size = size;        // Set size
    new_chunk->next = NULL;        // This is the last node, hence set next to NULL

    // Insert the new chunk into the linked list
    if (obj->chunks == NULL)
    {
        obj->chunks = new_chunk; // If the list is empty, set new node as head
    }
    else
    {
        Chunk *current = obj->chunks;
        while (current->next != NULL)
        {
            current = current->next; // Traverse to the end of the list
        }
        current->next = new_chunk; // Append the new node at the end
    }
}


//Searches for a chunk node in the linked list that matches the specified hash.
Chunk* find_chunk_with_hash(Bpkg_obj *obj, const char *hash) {
    if (obj == NULL || hash == NULL) {
        return NULL;
    }

    Chunk *current = obj->chunks;
    while (current != NULL) {
        if (strcmp(current->hash, hash) == 0) {
            return current;
        }
        current = current->next;
    }
    return NULL;
}


/**
 * Deallocates memory at the end of the program,
 * make sure it has been completely deallocated
 */
void bpkg_obj_destroy(struct bpkg_obj* obj) {
        if (obj == NULL)
    {
        return; // If the object is NULL, there's nothing to free
    }

    // Free the memory allocated for identity and filename strings
    free(obj->ident);
    obj->ident = NULL; // Nullify the pointer after freeing
    free(obj->filename);
    obj->filename = NULL; // Nullify the pointer after freeing

    // Free all nodes in the hash list
    while (obj->hashs != NULL)
    {
        Hashs *temp = obj->hashs;
        obj->hashs = obj->hashs->next; // Move to the next node
        free(temp->hash);              // Free the string allocated for the hash
        temp->hash = NULL;             // Nullify the pointer after freeing
        free(temp);                    // Free the node itself
    }

    // Free all nodes in the chunk list
    while (obj->chunks != NULL)
    {
        Chunk *temp = obj->chunks;
        obj->chunks = obj->chunks->next; // Move to the next node
        free(temp->hash);                // Free the string allocated for the hash
        temp->hash = NULL;               // Nullify the pointer after freeing
        free(temp);                      // Free the node itself
    }

    // Finally, free the main object structure
    free(obj);
    obj = NULL; // Nullify the main structure pointer after freeing
}





void print_hashs(Hashs *hash_list) {
    Hashs *current = hash_list;
    int count = 0;
    while (current != NULL) {
        fprintf(stderr, "Hash %d: %s\n", count, current->hash);
        current = current->next;
        count++;
    }
}

void print_chunks(Chunk *chunk_list) {
    Chunk *current = chunk_list;
    int count = 0;
    while (current != NULL) {
        fprintf(stderr, "Chunk %d: Hash = %s, Offset = %u, Size = %u\n", count, current->hash, current->offset, current->size);
        current = current->next;
        count++;
    }
}

void print_bpkg_obj(Bpkg_obj *obj) {
    if (obj == NULL) {
        fprintf(stderr, "Bpkg_obj is NULL\n");
        return;
    }

    fprintf(stderr, "Bpkg_obj details:\n");
    fprintf(stderr, "Ident: %s\n", obj->ident ? obj->ident : "NULL");
    fprintf(stderr, "Filename: %s\n", obj->filename ? obj->filename : "NULL");
    fprintf(stderr, "Tree height: %d\n", obj->tree_height);
    fprintf(stderr, "Size: %u\n", obj->size);
    fprintf(stderr, "Number of hashes: %u\n", obj->nhashes);
    fprintf(stderr, "Hashes:\n");
    print_hashs(obj->hashs);
    fprintf(stderr, "Number of chunks: %u\n", obj->nchunks);
    fprintf(stderr, "Chunk:\n");
    print_chunks(obj->chunks);
}