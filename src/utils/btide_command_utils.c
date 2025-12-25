#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <unistd.h>
#include "../../include/utils/btide_command_utils.h"
#include "../../include/common/pkgmain_common.h"
#include "../../include/common/btide_common.h"

// Check if file descriptor is open
int is_fd_open(int fd)
{
    int result = fcntl(fd, F_GETFL);
    if (result == -1 && errno == EBADF)
    {
        return 0;
    }
    return 1;
}

// Validate IP address
int is_valid_ip(const char *ip)
{
    struct sockaddr_in sa;
    int result = inet_pton(AF_INET, ip, &(sa.sin_addr));
    return result == 1;
}

// Validate port number
int is_valid_port(const char *port)
{
    char *endptr;
    long int port_num = strtol(port, &endptr, 10);

    if (*endptr != '\0' || endptr == port || port_num < 1 || port_num > 65535)
    {
        return 0;
    }

    return 1;
}

// Check for timeouts and handle peer nodes
void check_for_timeouts(Peer_node **peer_list)
{
    time_t now = time(NULL);
    Peer_node *current = *peer_list;
    Peer_node *prev = NULL;

    while (current != NULL)
    {
        if (current->waiting_for_acp && (now - current->connection_time) > TIMEOUT)
        {
            close(current->fd);
            if (prev == NULL)
            {
                *peer_list = current->next;
                free(current);
                current = *peer_list;
            }
            else
            {
                prev->next = current->next;
                free(current);
                current = prev->next;
            }
        }
        else if (current->waiting_for_ack && (now - current->connection_time) > TIMEOUT)
        {
            close(current->fd);
            if (prev == NULL)
            {
                *peer_list = current->next;
                free(current);
                current = *peer_list;
            }
            else
            {
                prev->next = current->next;
                free(current);
                current = prev->next;
            }
        }
        else if (current->waiting_for_pog && (now - current->ping_time) > TIMEOUT)
        {
            close(current->fd);
            if (prev == NULL)
            {
                *peer_list = current->next;
                free(current);
                current = *peer_list;
            }
            else
            {
                prev->next = current->next;
                free(current);
                current = prev->next;
            }
        }
        else
        {
            prev = current;
            current = current->next;
        }
    }
}

// Fetch a chunk of data from a peer
void fetch_chunk(const char *ip, const char *port_str, Bpkg_obj *bpkg_obj, Chunk *chunk, Peer_node **peer_list)
{
    Peer_node *peer = find_peer_node(*peer_list, ip, port_str);
    if (peer == NULL)
    {
        printf("Unable to request chunk, peer not in list\n");
        return;
    }

    uint8_t payload[PAYLOAD_MAX];
    memset(payload, 0, sizeof(payload));
    uint8_t *ptr = payload;

    *((uint32_t *)ptr) = chunk->offset;
    ptr += sizeof(uint32_t);

    *((uint32_t *)ptr) = chunk->size;
    ptr += sizeof(uint32_t);

    strncpy((char *)ptr, chunk->hash, HASH_LENGTH);

    ptr += HASH_LENGTH;

    strncpy((char *)ptr, bpkg_obj->ident, IDENT_LENGTH);
    ptr[IDENT_LENGTH - 1] = '\0';

    struct btide_packet req_pkt = create_btide_packet("REQ", payload, sizeof(payload));

    if (send(peer->fd, &req_pkt, sizeof(req_pkt), 0) == -1)
    {
        perror("send");
        close(peer->fd);
        remove_peer_node(peer_list, peer);
        return;
    }
}

// Handle response packet from a peer
void handle_res_packet(const struct btide_packet *res_pkt, Bpkg_List *bpkg_list)
{
    count = count + 1;

    uint32_t offset = *((uint32_t *)res_pkt->pl.data);

    uint16_t data_len = *((uint16_t *)(res_pkt->pl.data + sizeof(uint32_t) + MAX_DATA));

    char data[MAX_DATA];
    memcpy(data, res_pkt->pl.data + sizeof(uint32_t), MAX_DATA);

    char chunk_hash[HASH_LENGTH + 1];
    memcpy(chunk_hash, res_pkt->pl.data + sizeof(uint32_t) + MAX_DATA + sizeof(uint16_t), HASH_LENGTH);
    chunk_hash[HASH_LENGTH] = '\0';

    char identifier[IDENT_LENGTH];
    memcpy(identifier, res_pkt->pl.data + sizeof(uint32_t) + MAX_DATA + sizeof(uint16_t) + HASH_LENGTH, IDENT_LENGTH);

    Bpkg_obj *bpkg_obj = find_bpkg_obj_by_ident(bpkg_list, identifier);

    if (bpkg_obj == NULL)
    {
        fprintf(stderr, "Unable to find package with identifier: %s\n", identifier);
        return;
    }

    FILE *file = fopen(bpkg_obj->filename, "r+b");

    if (file == NULL)
    {
        file = fopen(bpkg_obj->filename, "w+b");
        if (file == NULL)
        {
            perror("fopen");
            return;
        }

        char *buffer = (char *)calloc(bpkg_obj->size, sizeof(char));
        if (buffer == NULL)
        {
            perror("calloc");
            fclose(file);
            return;
        }

        if (fwrite(buffer, sizeof(char), bpkg_obj->size, file) != bpkg_obj->size)
        {
            perror("fwrite set size");
            free(buffer);
            fclose(file);
            return;
        }

        free(buffer);

        freopen(bpkg_obj->filename, "r+b", file);
        if (file == NULL)
        {
            perror("freopen");
            return;
        }
    }

    fseek(file, offset, SEEK_SET);

    if (fwrite(data, 1, data_len, file) != data_len)
    {
        perror("fwrite");
        fclose(file);
        return;
    }

    fclose(file);
}

// Handle request packet from a peer
void handle_req_packet(Peer_node *peer, const struct btide_packet *req_pkt, Bpkg_List *bpkg_list, Peer_node **peer_list)
{
    uint32_t offset = *((uint32_t *)req_pkt->pl.data);

    uint32_t data_len = *((uint32_t *)(req_pkt->pl.data + sizeof(uint32_t)));

    char chunk_hash[HASH_LENGTH + 1];
    memcpy(chunk_hash, req_pkt->pl.data + 2 * sizeof(uint32_t), HASH_LENGTH);
    chunk_hash[HASH_LENGTH] = '\0';

    char identifier[IDENT_LENGTH];
    memcpy(identifier, req_pkt->pl.data + 2 * sizeof(uint32_t) + HASH_LENGTH, IDENT_LENGTH);

    Bpkg_obj *bpkg_obj = find_bpkg_obj_by_ident(bpkg_list, identifier);
    if (bpkg_obj == NULL)
    {
        printf("Unable to find package with identifier: %s\n", identifier);
        return;
    }

    Chunk *chunk = find_chunk_with_hash(bpkg_obj, chunk_hash);
    if (chunk == NULL)
    {
        printf("Unable to find chunk with hash: %s\n", chunk_hash);
        return;
    }

    FILE *file = fopen(bpkg_obj->filename, "rb");
    if (file == NULL)
    {
        perror("fopen");
        return;
    }

    fseek(file, offset, SEEK_SET);

    uint16_t transform_data_len = (uint16_t)(data_len & 0xFFFF);

    uint16_t remaining_len = transform_data_len;

    uint32_t current_offset = offset;

    while (remaining_len > 0)
    {
        uint16_t chunk_data_len = remaining_len > MAX_DATA ? MAX_DATA : remaining_len;

        char data[MAX_DATA];

        size_t read_len = fread(data, 1, chunk_data_len, file);

        if (read_len <= 0)
        {
            perror("fread");
            break;
        }

        uint8_t payload[PAYLOAD_MAX] = {0};
        uint8_t *ptr = payload;

        *((uint32_t *)ptr) = current_offset;
        ptr += sizeof(uint32_t);

        memcpy(ptr, data, chunk_data_len);

        ptr = ptr + MAX_DATA;

        *((uint16_t *)ptr) = chunk_data_len;
        ptr = ptr + sizeof(uint16_t);

        memcpy(ptr, chunk_hash, HASH_LENGTH);
        ptr = ptr + HASH_LENGTH;

        memcpy(ptr, identifier, IDENT_LENGTH);

        struct btide_packet res_pkt = create_btide_packet("RES", payload, sizeof(payload));

        if (send(peer->fd, &res_pkt, sizeof(res_pkt), 0) == -1)
        {
            perror("send");
            close(peer->fd);
            remove_peer_node(peer_list, peer);
            return;
        }

        remaining_len = remaining_len - chunk_data_len;
        current_offset = current_offset + chunk_data_len;


    }

    fclose(file);
}

// Connect to a peer
void connect_peer(Peer_node **head, const char *address, const char *port, int epoll_fd)
{
    Peer_node *target_node = find_peer_node(*head, address, port);
    if (target_node != NULL)
    {
        printf("Already connected to peer\n");
        return;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));

    int connect_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (connect_fd == -1)
    {
        perror("Socket creation error");
        return;
    }

    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(port));

    if (inet_pton(AF_INET, address, &addr.sin_addr) <= 0)
    {
        perror("Invalid address/ Address not supported");
        return;
    }

    if (connect(connect_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1)
    {
        printf("Unable to connect to request peer\n");
        close(connect_fd);
        return;
    }

    if (make_socket_non_blocking(connect_fd) == -1)
    {
        perror("Failed to set client socket to non-blocking");
        close(connect_fd);
        return;
    }

    if (add_socket_to_epoll(epoll_fd, connect_fd, EPOLLIN | EPOLLET) == -1)
    {
        close(connect_fd);
        return;
    }

    Peer_node *new_peer = create_peer_node(connect_fd, addr);
    if (new_peer == NULL)
    {
        close(connect_fd);
        return;
    }
    new_peer->waiting_for_acp = 1;
    append_peer_list(head, new_peer);
}

// Disconnect from a peer
void disconnect_peer(Peer_node **head, const char *address, const char *port)
{
    Peer_node *target_node = find_peer_node(*head, address, port);
    if (target_node == NULL)
    {
        printf("Unknown peer, not connected\n");
        return;
    }

    uint8_t payload[PAYLOAD_MAX] = {0};
    size_t payload_len = 0;

    struct btide_packet send_packet = create_btide_packet("DSN", payload, payload_len);

    ssize_t nwritten = send(target_node->fd, &send_packet, sizeof(send_packet), 0);
    if (nwritten <= 0)
    {
    }

    close(target_node->fd);
    remove_peer_node(head, target_node);
    printf("Disconnected from peer\n");
}

// Add a package to the list
void add_package(const char *path, Bpkg_List *list, Config config)
{
    struct bpkg_obj *obj = NULL;

    if (access(path, F_OK) != 0)
    {
        printf("Cannot open file\n");
        return;
    }

    int fd = open_file(path);
    if (fd == -1)
    {
        printf("Cannot open file\n");
        return;
    }

    size_t size = file_size(fd);
    if (size == 0)
    {
        close(fd);
        return;
    }

    char *mapped_data = map_file(fd, size);
    if (mapped_data == NULL)
    {
        close(fd);
        return;
    }

    obj = process_mapped_file(mapped_data, size);
    pass_chunk_descriptor = 0;

    close(fd); // Ensure the file descriptor is closed
    if (obj == NULL)
    {
        printf("Unable to parse bpkg file\n");
        return;
    }

    set_filename_with_directory(obj, &config);

    add_bpkg_obj(list, obj);
}

// Remove a package from the list
void remove_package(Bpkg_List *list, char *ident)
{
    Bpkg_obj *node = find_bpkg_obj_by_ident(list, ident);
    if (node == NULL)
    {
        printf("Identifier provided does not match managed packages\n");
    }
    else
    {
        delete_bpkg_obj(list, node);
        printf("Package has been removed\n");
    }
}

// List all packages
void list_packages(Bpkg_List *list)
{
    print_bpkg_list_and_objs(list);
}

// Send ping to all peers
void send_png_to_peers(Peer_node *peer_list)
{
    Peer_node *current = peer_list;
    if (current == NULL)
    {
        printf("Not connected to any peers\n");
    }
    while (current != NULL)
    {
        struct btide_packet png_pkt = create_btide_packet("PNG", NULL, 0);
        send(current->fd, &png_pkt, sizeof(png_pkt), 0);
        current->ping_time = time(NULL);
        current->waiting_for_pog = 1;
        current = current->next;
    }
}
