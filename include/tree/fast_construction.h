#ifndef FAST_CONSTRUCTION_H
#define FAST_CONSTRUCTION_H

#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include "merkletree.h"
#include "../utils/tree_utils.h"
#include "../struct/bpkg.h"  // Include this header for Bpkg_obj definition
#include "../crypt/sha256.h"
#include "../io/binary_read.h"
#include "../io/slow_load.h"
#include "../../include/phread/phread_pool.h"




struct merkle_tree_node* create_node(unsigned int key, int level);

void init_merkle_tree(struct merkle_tree_node** node, unsigned int key, int current_level, int max_level);

void create_merkle_tree(struct merkle_tree *tree, int height);

void initialize_all_leaf_nodes(Bpkg_obj *obj, struct merkle_tree_node *node, Hashs **hashs_array, Chunk **chunks_array);

void calculate_parent_hashes(void *arg);

void add_parent_hash_tasks(thread_pool_t *pool, struct merkle_tree_node *node);

struct merkle_tree_node *build_merkle_tree_parallel(Bpkg_obj *obj,thread_pool_t *pool);

#endif // FAST_CONSTRUCTION_H