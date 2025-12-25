#include "../../include/common/pkgmain_common.h"






struct bpkg_query get_valid_leaf_node_hashes(struct merkle_tree_node *root, uint32_t chunks_num)
{
    struct bpkg_query query = {0}; // Initialize the query result
    query.hashes = malloc(chunks_num * sizeof(char *));
    if (query.hashes == NULL)
    {
        perror("Memory allocation failed for hashes array");
        return query;
    }

    int count = 0;
    collect_valid_leaf_node_hashes(root, query.hashes, &count, chunks_num);
    query.len = count;

    return query;
}
void collect_valid_leaf_node_hashes(struct merkle_tree_node *node, char **hashes, int *count, uint32_t chunks_num)
{
    if (node == NULL || *count >= chunks_num)
    {
        return;
    }

    if (node->is_leaf && node->is_valid)
    {
        hashes[*count] = strdup(node->computed_hash);
        if (hashes[*count] == NULL)
        {
            perror("Memory allocation failed for hash copy");
            return;
        }
        (*count)++;
    }

    uint32_t chunks = chunks_num;

    collect_valid_leaf_node_hashes(node->left, hashes, count, chunks);
    collect_valid_leaf_node_hashes(node->right, hashes, count, chunks);
}


// Function to recursively traverse the Merkle tree and collect valid hashes
void traverse_to_get_min_completed(struct merkle_tree_node *node, struct bpkg_query *qry)
{
    if (!node)
        return;

    if (node->is_valid)
    {

        qry->hashes[qry->len] = strdup(node->computed_hash);
        qry->len++;
    }
    else
    {
      
        traverse_to_get_min_completed(node->left, qry);
        traverse_to_get_min_completed(node->right, qry);
    }
}


// Function to find the Merkle tree node with the given hash
struct merkle_tree_node *find_merkle_tree_node(struct merkle_tree_node *node, char *hash)
{
    if (!node)
        return NULL;
    if (strncmp(node->expected_hash, hash, SHA256_CHUNK_SZ) == 0)
        return node;

    struct merkle_tree_node *left_result = find_merkle_tree_node(node->left, hash);
    if (left_result)
        return left_result;

    return find_merkle_tree_node(node->right, hash);
}

// Function to collect all chunk hashes from a Merkle tree node
void collect_chunk_hashes_according_to_hash(struct merkle_tree_node *node, struct bpkg_obj *bpkg, struct bpkg_query *qry)
{
    if (!node)
        return;
    if (node->is_leaf)
    {

        qry->hashes[qry->len] = strdup(node->expected_hash);
        qry->len++;
    }
    else
    {
        collect_chunk_hashes_according_to_hash(node->left, bpkg, qry);
        collect_chunk_hashes_according_to_hash(node->right, bpkg, qry);
    }
}