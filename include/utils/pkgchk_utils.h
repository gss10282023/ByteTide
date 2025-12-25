#include <stdint.h> // For uint32_t
#include "../struct/bpkg.h"
#include "../tree/merkletree.h"



void collect_valid_leaf_node_hashes(struct merkle_tree_node *node, char **hashes, int *count, uint32_t chunks_num);
struct bpkg_query get_valid_leaf_node_hashes(struct merkle_tree_node *root, uint32_t chunks_num);
void traverse_to_get_min_completed(struct merkle_tree_node *node, struct bpkg_query *qry);
struct merkle_tree_node *find_merkle_tree_node(struct merkle_tree_node *node, char *hash);
void collect_chunk_hashes_according_to_hash(struct merkle_tree_node *node, struct bpkg_obj *bpkg, struct bpkg_query *qry);