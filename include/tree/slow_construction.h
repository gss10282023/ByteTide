#ifndef SLOW_CONSTRUCTION_H
#define SLOW_CONSTRUCTION_H
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "merkletree.h"

#include "../utils/tree_utils.h"
#include "../struct/bpkg.h"  // Include this header for Bpkg_obj definition

#include "../crypt/sha256.h"
#include "../io/binary_read.h"
#include "../io/slow_load.h"



struct merkle_tree_node *create_merkle_tree_node(int is_leaf, const char *expected_hash);
// struct merkle_tree_node **initialize_leaf_nodes(Bpkg_obj *obj);
struct merkle_tree_node *build_merkle_tree(Bpkg_obj *obj);


#endif // SLOW_CONSTRUCTION_H