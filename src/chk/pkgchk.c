#include <stdlib.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <time.h>
#include "../../include/chk/pkgchk.h"
#include "../../include/io/slow_load.h"
#include "../../include/common/pkgmain_common.h"



// PART 1

/**
 * Loads the package for when a valid path is given
 */
struct bpkg_obj *bpkg_load(const char *path)
{
    struct bpkg_obj *obj = NULL;
    obj = handle_file_operations(path);
    return obj;
}

/**
 * Checks to see if the referenced filename in the bpkg file
 * exists or not.
 * @param bpkg, constructed bpkg object
 * @return query_result, a single string should be
 *      printable in hashes with len sized to 1.
 * 		If the file exists, hashes[0] should contain "File Exists"
 *		If the file does not exist, hashes[0] should contain "File Created"
 */
struct bpkg_query bpkg_file_check(struct bpkg_obj *bpkg)
{
    struct bpkg_query qry = {0}; // Initialize the struct to zero
    int fd;

    // Initialize the query result
    qry.hashes = malloc(sizeof(char *)); // Allocate memory for a pointer to a string
    if (!qry.hashes)
    {
        // Handle memory allocation failure (basic handling here)
        return qry; // Could need more complex error handling in a real scenario
    }
    qry.len = 1;

    // Try to open the file
    fd = open(bpkg->filename, O_RDONLY | O_CREAT, 0644);
    if (fd == -1)
    {
        // File open failed, could need error handling
        qry.hashes[0] = strdup("File Created"); // Assume file creation for simplicity
    }
    else
    {
        // File opened successfully, check if it was newly created
        off_t file_size = lseek(fd, 0, SEEK_END); // Determine the file size
        if (file_size == 0)
        {
            // File is newly created
            qry.hashes[0] = strdup("File Created");
        }
        else
        {
            // File already exists
            qry.hashes[0] = strdup("File Exists");
        }
        close(fd); // Close the file descriptor
    }

    return qry;
}

/**
 * Retrieves a list of all hashes within the package/tree
 * @param bpkg, constructed bpkg object
 * @return query_result, This structure will contain a list of hashes
 * 		and the number of hashes that have been retrieved
 */
struct bpkg_query bpkg_get_all_hashes(struct bpkg_obj *bpkg)
{
    struct bpkg_query qry = {0};

    // Calculate total number of hashes
    uint32_t total_hashes = bpkg->nhashes + bpkg->nchunks;

    // Allocate memory for the hashes array
    qry.hashes = (char **)malloc(total_hashes * sizeof(char *));
    if (qry.hashes == NULL)
    {
        // Handle memory allocation failure
        qry.len = 0;
        return qry;
    }

    // Copy hashes from bpkg->hashs
    Hashs *current_hashs = bpkg->hashs;
    size_t index = 0;
    while (current_hashs != NULL && index < bpkg->nhashes)
    {
        qry.hashes[index] = strdup(current_hashs->hash);
        if (qry.hashes[index] == NULL)
        {
            // Handle strdup failure, clean up allocated memory
            for (size_t j = 0; j < index; j++)
            {
                free(qry.hashes[j]);
            }
            free(qry.hashes);
            qry.len = 0;
            return qry;
        }
        current_hashs = current_hashs->next;
        index++;
    }

    // Copy hashes from bpkg->chunks
    Chunk *current_chunks = bpkg->chunks;
    while (current_chunks != NULL && index < total_hashes)
    {
        qry.hashes[index] = strdup(current_chunks->hash);
        if (qry.hashes[index] == NULL)
        {
            // Handle strdup failure, clean up allocated memory
            for (size_t j = 0; j < index; j++)
            {
                free(qry.hashes[j]);
            }
            free(qry.hashes);
            qry.len = 0;
            return qry;
        }
        current_chunks = current_chunks->next;
        index++;
    }

    // Set the length of the hashes array
    qry.len = total_hashes;

    return qry;
}

/**
 * Retrieves all completed chunks of a package object
 * @param bpkg, constructed bpkg object
 * @return query_result, This structure will contain a list of hashes
 * 		and the number of hashes that have been retrieved
 */
struct bpkg_query bpkg_get_completed_chunks(struct bpkg_obj *bpkg, thread_pool_t *pool)
{
    struct bpkg_query qry = {0}; // Initialize the query result

    //const clock_t tick = clock();
    struct merkle_tree_node *parse = build_merkle_tree_parallel(bpkg,pool);
    //const clock_t tock = clock();
   // printf("Time elapsed: %fs\n", (double) (tock - tick) / CLOCKS_PER_SEC);

    
    uint32_t total_hashes = bpkg->nhashes + bpkg->nchunks;
    if (!parse)
    {
        bpkg_obj_destroy(bpkg);
        return qry;
    }

    struct merkle_tree *mtree = malloc(sizeof(struct merkle_tree));
    mtree->n_nodes = total_hashes;
    mtree->root = parse;

    qry = get_valid_leaf_node_hashes(mtree->root, bpkg->nchunks);

    free_merkle_tree(mtree);

    return qry;
}


/**
 * Gets only the required/min hashes to represent the current completion state
 * Return the smallest set of hashes of completed branches to represent
 * the completion state of the file.
 *
 * @param bpkg, constructed bpkg object
 * @return query_result, This structure will contain a list of hashes
 * 		and the number of hashes that have been retrieved
 */
struct bpkg_query bpkg_get_min_completed_hashes(struct bpkg_obj *bpkg, thread_pool_t *pool)
{

    struct bpkg_query qry = {0};
    if (!bpkg || !bpkg->hashs || !bpkg->chunks)
        return qry;

    // Initialize an array to store hashes
    uint32_t total_hashes = bpkg->nhashes + bpkg->nchunks;

    qry.hashes = malloc(total_hashes * sizeof(char *));
    if (!qry.hashes)
        return qry; // Memory allocation failed

    qry.len = 0;

    // Traverse the Merkle tree starting from the root

    struct merkle_tree_node *parse = build_merkle_tree_parallel(bpkg,pool);
    if (!parse)
    {
        bpkg_obj_destroy(bpkg);
        return qry;
    }

    struct merkle_tree *mtree = malloc(sizeof(struct merkle_tree));
    if (!mtree)
    {
        free_merkle_tree_node(parse);
        bpkg_obj_destroy(bpkg);
        return qry;
    }

    mtree->n_nodes = 0;
    mtree->root = parse;
 


   // print_merkle_tree(parse);

    traverse_to_get_min_completed(mtree->root, &qry);
    free_merkle_tree(mtree);

    return qry;
}



/**
 * Retrieves all chunk hashes given a certain an ancestor hash (or itself)
 * Example: If the root hash was given, all chunk hashes will be outputted
 * 	If the root's left child hash was given, all chunks corresponding to
 * 	the first half of the file will be outputted
 * 	If the root's right child hash was given, all chunks corresponding to
 * 	the second half of the file will be outputted
 * @param bpkg, constructed bpkg object
 * @return query_result, This structure will contain a list of hashes
 * 		and the number of hashes that have been retrieved
 */
struct bpkg_query bpkg_get_all_chunk_hashes_from_hash(struct bpkg_obj *bpkg,
                                                      char *hash, thread_pool_t *pool)
{

    struct bpkg_query qry = {0};
    if (!bpkg || !bpkg->hashs || !bpkg->chunks || !hash )
        return qry;

    // Initialize an array to store hashes
    qry.hashes = malloc(bpkg->nchunks * sizeof(char *));
    if (!qry.hashes)
        return qry; // Memory allocation failed

    qry.len = 0;

    // Find the node with the given hash
    struct merkle_tree_node *parse = build_merkle_tree_parallel(bpkg, pool);
    if (!parse)
    {
        bpkg_obj_destroy(bpkg);
        return qry;
    }

    struct merkle_tree *mtree = malloc(sizeof(struct merkle_tree));
    if (!mtree)
    {
        free_merkle_tree_node(parse);
        bpkg_obj_destroy(bpkg);
        return qry;
    }

    mtree->n_nodes = 0;
    mtree->root = parse;

    struct merkle_tree_node *node = find_merkle_tree_node(mtree->root, hash);

    // print_merkle_tree(parse);

    if (node)
    {
        collect_chunk_hashes_according_to_hash(node, bpkg, &qry);
    }

    free_merkle_tree(mtree);

    return qry;
}

/**
 * Deallocates the query result after it has been constructed from
 * the relevant queries above.
 */
void bpkg_query_destroy(struct bpkg_query *qry)
{
    if (qry == NULL)
        return; // If the query pointer is NULL, nothing to free

    // Free each string in the hashes array
    for (size_t i = 0; i < qry->len; i++)
    {
        free(qry->hashes[i]); // Free the string
    }

    // Free the array of pointers
    free(qry->hashes);

    // Optionally reset the structure's fields
    qry->hashes = NULL;
    qry->len = 0;
}
