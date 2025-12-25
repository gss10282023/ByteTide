#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include "../../include/struct/bpkg.h"


// Function to calculate the length of the chunk linked list
size_t chunk_list_length(Chunk *head) {
    size_t length = 0;
    while (head != NULL) {
        length++;
        head = head->next;
    }
    return length;
}


// Function to convert the chunk linked list to an array
Chunk **chunk_list_to_array(Chunk *head) {
    size_t length = chunk_list_length(head);
    Chunk **array = malloc(length * sizeof(Chunk *));
    if (array == NULL) {
        perror("Failed to allocate memory for chunk array");
        exit(EXIT_FAILURE);
    }

    for (size_t i = 0; i < length; i++) {
        array[i] = head;
        head = head->next;
    }
    return array;
}




// Helper function to free the chunk linked list
void free_chunk_list(Chunk *head) {
    while (head != NULL) {
        Chunk *temp = head;
        head = head->next;
        free(temp->hash);
        free(temp);
    }
}