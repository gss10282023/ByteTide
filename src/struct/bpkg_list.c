#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include "../../include/struct/bpkg_list.h"
#include "../../include/common/pkgmain_common.h"

#define IDENT_MAX_LENGTH 32
#define IDENT_BUFFER_SIZE (IDENT_MAX_LENGTH + 1)

void init_bpkg_list(Bpkg_List *list)
{
    list->head = NULL;
}

void add_bpkg_obj(Bpkg_List *list, Bpkg_obj *obj)
{
    Bpkg_List_Node *new_node = malloc(sizeof(Bpkg_List_Node));
    // Create a thread pool to handle parallel hash computations.

    int height = obj->tree_height;
    int num_nodes = (1 << height) - 1;
    thread_pool_t *pool = thread_pool_create(num_nodes);
    if (pool == NULL) // Check if the thread pool was successfully created.
    {
        return;
    }

    if (new_node == NULL)
    {
        return;
    }
    new_node->bpkg_obj = obj;
    new_node->next = NULL;

    struct merkle_tree_node *merkle_root = build_merkle_tree_parallel(obj, pool);
    if (merkle_root)
    {
        new_node->is_complete = merkle_root->is_valid;
        free_merkle_tree_node(merkle_root);
    }
    else
    {
        if (new_node->bpkg_obj)
        {
            bpkg_obj_destroy(new_node->bpkg_obj);
        }
        thread_pool_destroy(pool);
        free(new_node);
        return;
    }

    // Clean up: destroy the thread pool and free memory used by arrays.
    thread_pool_destroy(pool);

    if (list->head == NULL)
    {
        list->head = new_node;
    }
    else
    {
        Bpkg_List_Node *current = list->head;
        while (current->next != NULL)
        {
            current = current->next;
        }
        current->next = new_node;
    }
}

void delete_bpkg_obj(Bpkg_List *list, Bpkg_obj *obj)
{
    if (list == NULL || list->head == NULL || obj == NULL)
    {
        return;
    }

    Bpkg_List_Node *current = list->head;
    Bpkg_List_Node *previous = NULL;

    while (current != NULL)
    {
        if (current->bpkg_obj == obj)
        {
            if (previous == NULL)
            {
                list->head = current->next;
            }
            else
            {
                previous->next = current->next;
            }

            if (current->bpkg_obj != NULL)
            {
                bpkg_obj_destroy(current->bpkg_obj);
            }

            free(current);
            return;
        }

        previous = current;
        current = current->next;
    }
}

Bpkg_obj *find_bpkg_obj_by_ident(Bpkg_List *list, const char *ident)
{
    Bpkg_List_Node *current = list->head;
    while (current != NULL)
    {
        if (strncmp(current->bpkg_obj->ident, ident, 20) == 0)
        {
            return current->bpkg_obj;
        }
        current = current->next;
    }
    return NULL;
}

void free_bpkg_list_node(Bpkg_List_Node *node)
{
    while (node != NULL)
    {
        Bpkg_List_Node *next = node->next;
        if (node->bpkg_obj != NULL)
        {
            bpkg_obj_destroy(node->bpkg_obj);
        }
        free(node);
        node = next;
    }
}

void free_bpkg_list(Bpkg_List *list)
{
    if (list == NULL)
        return;

    free_bpkg_list_node(list->head);

    // free(list);
}

void print_bpkg_list_and_objs(const Bpkg_List *list)
{
    if (list == NULL || list->head == NULL)
    {
        printf("No packages managed\n");
        return;
    }

    Bpkg_List_Node *current = list->head;
    int node_index = 1;
    while (current != NULL)
    {
        printf("%d. ", node_index);
        if (current->bpkg_obj && current->bpkg_obj->ident)
        {
            char ident_buffer[IDENT_BUFFER_SIZE];
            strncpy(ident_buffer, current->bpkg_obj->ident, IDENT_MAX_LENGTH);
            ident_buffer[IDENT_MAX_LENGTH] = '\0';
            printf("%s, ", ident_buffer);
        }

        if (current->bpkg_obj && current->bpkg_obj->filename)
        {
            printf("%s : %s", current->bpkg_obj->filename, (current->is_complete ? "COMPLETED" : "INCOMPLETE"));
        }

        printf("\n");
        current = current->next;
        node_index++;
    }
}
