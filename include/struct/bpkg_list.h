#ifndef BPKG_LIST_H
#define BPKG_LIST_H
#include <stddef.h>
#include <stdint.h>
#include "bpkg.h"


typedef struct bpkg_list_node {
    Bpkg_obj *bpkg_obj;
    int is_complete;
    struct bpkg_list_node *next;
} Bpkg_List_Node;

typedef struct {
    Bpkg_List_Node *head;
} Bpkg_List;


void init_bpkg_list(Bpkg_List *list);
void add_bpkg_obj(Bpkg_List *list, Bpkg_obj *obj);
void delete_bpkg_obj(Bpkg_List *list, Bpkg_obj *obj);
Bpkg_obj *find_bpkg_obj_by_ident(Bpkg_List *list, const char *ident);
void free_bpkg_list_node(Bpkg_List_Node *node);
void free_bpkg_list(Bpkg_List *list);
void print_bpkg_list_and_objs(const Bpkg_List *list);

#endif // BPKG_LIST_H