#ifndef HASHS_H
#define HASHS_H

#include <stddef.h>
#include <stdint.h>

typedef struct hash
{
    char *hash;
    struct hash *next;
} Hashs;

// Function to calculate the length of the hash linked list
size_t hash_list_length(Hashs *head);

// Function to convert the hash linked list to an array
Hashs **hash_list_to_array(Hashs *head);

// Helper function to free the hash linked list
void free_hash_list(Hashs *head);

#endif /* HASHS_H */
