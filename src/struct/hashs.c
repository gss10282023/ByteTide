#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include "../../include/struct/bpkg.h"


// Function to calculate the length of the hash linked list
size_t hash_list_length(Hashs *head) {
    size_t length = 0;
    while (head != NULL) {
        length++;
        head = head->next;
    }
    return length;
}


// Function to convert the hash linked list to an array
Hashs **hash_list_to_array(Hashs *head) {
    size_t length = hash_list_length(head);
    Hashs **array = malloc(length * sizeof(Hashs *));
    if (array == NULL) {
        perror("Failed to allocate memory for hash array");
        exit(EXIT_FAILURE);
    }

    for (size_t i = 0; i < length; i++) {
        array[i] = head;
        head = head->next;
    }
    return array;
}


// Helper function to free the hash linked list
void free_hash_list(Hashs *head) {
    while (head != NULL) {
        Hashs *temp = head;
        head = head->next;
        free(temp->hash);
        free(temp);
    }
}
