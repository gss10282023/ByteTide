#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
#include <limits.h>
#include "../../include/common/btide_common.h"
#include "../../include/btide_command/btide_command.h"

// Global variable to count
int count = 0;

// Main function to run the program
void run_program(const char *config_file)
{
    // Initialize package list
    Bpkg_List bpkg_list;
    init_bpkg_list(&bpkg_list);

    int server_fd, epoll_fd;
    int should_exit = 0;
    int cores = get_cpu_cores();
    struct epoll_event *events = malloc(cores * 2 * sizeof(struct epoll_event));
    Peer_node *peer_list = NULL;
    Config config;

    // Parse configuration file
    parse_config(config_file, &config);
    create_directory(config.directory);

    // Create epoll instance and bind server
    epoll_fd = create_epoll_instance();
    server_fd = create_and_bind(&config);

    if (epoll_fd == -1 || server_fd == -1 || events == NULL)
    {
        if (is_fd_open(server_fd))
            close(server_fd);
        if (is_fd_open(epoll_fd))
            close(epoll_fd);
        if (events)
           free(events);
        EXIT_FAILURE;
    }

    // Add server_fd and stdin to epoll instance
    int result_server = add_socket_to_epoll(epoll_fd, server_fd, EPOLLIN | EPOLLET);
    int result_stdin = add_socket_to_epoll(epoll_fd, STDIN_FILENO, EPOLLIN);
    int non_block_result = make_socket_non_blocking(STDIN_FILENO);

    if (result_server == -1 || result_stdin == -1 || non_block_result == -1)
    {
        if (is_fd_open(server_fd))
            close(server_fd);
        if (is_fd_open(epoll_fd))
            close(epoll_fd);
        EXIT_FAILURE;
    }

    // Event loop
    while (!should_exit)
    {
        int n = epoll_wait(epoll_fd, events, cores * 2, 500);
        clearerr(stderr);
        if (n == -1)
        {
            if (errno == EINTR)
            {
                continue;
            }
            else
            {
                perror("epoll_wait");
                break;
            }
        }
        for (int i = 0; i < n; i++)
        {
            if (events[i].events & (EPOLLERR | EPOLLHUP | EPOLLRDHUP))
            {
                fprintf(stderr, "epoll error\n");
                close(events[i].data.fd);
                remove_peer_node(&peer_list, find_peer_by_fd(peer_list, events[i].data.fd));
            }
            else if (events[i].data.fd == server_fd)
            {
                handle_new_connection(server_fd, epoll_fd, &peer_list);
            }
            else if (events[i].data.fd == STDIN_FILENO)
            {
                should_exit = handle_user_input(config, &bpkg_list, &peer_list, epoll_fd);
            }
            else
            {
                handle_peer_event(events[i].data.fd, &peer_list, &bpkg_list);
            }
        }
        check_for_timeouts(&peer_list);
    }

    close(server_fd);
    close(epoll_fd);
    free_peer_list(peer_list);
    free(events);
    free_bpkg_list(&bpkg_list);
}

// Handle peer node events
void handle_peer_event(int fd, Peer_node **peer_list, Bpkg_List *bpkg_list)
{
    while (1)
    {
        Peer_node *peer = find_peer_by_fd(*peer_list, fd);
        if(peer == NULL){
            return;
        }
        struct btide_packet pkt;
        int len = recv(peer->fd, &pkt, sizeof(pkt), 0);
        if (len > 0)
        {
            if (check_msg_code(&pkt, "ACP") && peer->waiting_for_acp)
            {
                printf("Connection established with peer\n");
                struct btide_packet ack_pkt = create_btide_packet("ACK", NULL, 0);
                ssize_t nwritten;
                nwritten = send(peer->fd, &ack_pkt, sizeof(ack_pkt), 0);
                if (nwritten <= 0)
                {
                    close(fd);
                }
                peer->waiting_for_acp = 0;
            }
            else if (check_msg_code(&pkt, "ACK") && peer->waiting_for_ack)
            {
                peer->waiting_for_ack = 0;
            }
            else if (check_msg_code(&pkt, "DSN"))
            {
                close(peer->fd);
                remove_peer_node(peer_list, peer);
            }
            else if (check_msg_code(&pkt, "PNG"))
            {
                struct btide_packet pog_pkt = create_btide_packet("POG", NULL, 0);
                send(peer->fd, &pog_pkt, sizeof(pog_pkt), 0);
            }
            else if (check_msg_code(&pkt, "POG"))
            {
                peer->waiting_for_pog = 0;
                int all_pogs_received = 1;
                Peer_node *current = *peer_list;
                while (current != NULL)
                {
                    if (current->waiting_for_pog)
                    {
                        all_pogs_received = 0;
                        break;
                    }
                    current = current->next;
                }
                if (all_pogs_received)
                {
                    print_peer_list(*peer_list);
                }
            }
            else if (check_msg_code(&pkt, "REQ"))
            {
                handle_req_packet(peer, &pkt, bpkg_list, peer_list);
            }
            else if (check_msg_code(&pkt, "RES"))
            {
                handle_res_packet(&pkt, bpkg_list);
            }
        }
        else if (len == 0)
        {
            close(peer->fd);
            remove_peer_node(peer_list, peer);
        }
        else
        {
            if (errno == EAGAIN)
            {
                break;
            }
            else
            {
                perror("recv error");
                fprintf(stderr, "recv failed on fd %d\n", fd);
                close(peer->fd);
                remove_peer_node(peer_list, peer);
                break;
            }
        }
    }
}

// Handle user input from the terminal
int handle_user_input(Config config, Bpkg_List *bpkg_list, Peer_node **peer_list, int epoll_fd)
{
    char input[MAX_LINE_LENGTH];
    int is_fetching = 0;
    int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK);

    ssize_t bytes_read = read(STDIN_FILENO, input, sizeof(input) - 1);
    if (bytes_read <= 0)
    {
        if (errno == EAGAIN)
        {
            return 0;
        }
        perror("Read error");
        return 1;
    }

    input[bytes_read] = '\0';
    input[strcspn(input, "\n")] = 0;

    char *command = strtok(input, " ");
    if (!command)
    {
        printf("Invalid Input\n");
        return 0;
    }

    if (strcmp(command, "CONNECT") == 0)
    {
        char *address = strtok(NULL, " ");
        if (!address)
        {
            printf("Missing address and port argument\n");
            return 0;
        }
        char *ip = strtok(address, ":");
        char *port_str = strtok(NULL, ":");
        if (!ip || !port_str)
        {
            printf("Missing address and port argument\n");
            return 0;
        }
        if (is_valid_ip(ip) && is_valid_port(port_str))
        {
            connect_peer(peer_list, ip, port_str, epoll_fd);
        }
        else
        {
            printf("Missing address and port argument\n");
            return 0;
        }
    }
    else if (strcmp(command, "DISCONNECT") == 0)
    {
        char *address = strtok(NULL, " ");
        if (!address)
        {
            printf("Missing address and port argument\n");
            return 0;
        }
        char *ip = strtok(address, ":");
        char *port_str = strtok(NULL, ":");
        if (!ip || !port_str)
        {
            printf("Missing address and port argument\n");
            return 0;
        }
        if (is_valid_ip(ip) && is_valid_port(port_str))
        {
            disconnect_peer(peer_list, ip, port_str);
        }
        else
        {
            printf("Missing address and port argument\n");
            return 0;
        }
    }
    else if (strcmp(command, "ADDPACKAGE") == 0)
    {
        char *file = strtok(NULL, "\0");
        if (!file || *file == '\0')
        {
            printf("Missing file argument\n");
            return 0;
        }
        add_package(file, bpkg_list, config);
    }
    else if (strcmp(command, "REMPACKAGE") == 0)
    {
        char *ident = strtok(NULL, "\0");
        if (!ident || *ident == '\0' || strlen(ident) < 20)
        {
            printf("Missing identifier argument, please specify whole 1024 character or at least 20 characters\n");
            return 0;
        }
        remove_package(bpkg_list, ident);
    }
    else if (strcmp(command, "PACKAGES") == 0)
    {
        list_packages(bpkg_list);
    }
    else if (strcmp(command, "PEERS") == 0)
    {
        send_png_to_peers(*peer_list);
    }
    else if (strcmp(command, "FETCH") == 0)
    {
        if (is_fetching)
        {
            return 0;
        }
        is_fetching = 1;
        char *ip_port = strtok(NULL, " ");
        char *identifier = strtok(NULL, " ");
        char *hash = strtok(NULL, " ");
        char *offset_str = strtok(NULL, " ");

        if (!ip_port || !identifier || !hash)
        {
            printf("Missing arguments from command\n");
            return 0;
        }

        char *ip = strtok(ip_port, ":");
        char *port_str = strtok(NULL, ":");
        if (!ip || !port_str || !is_valid_ip(ip) || !is_valid_port(port_str))
        {
            printf("Unable to request chunk, peer not in list\n");
            return 0;
        }

        Peer_node *peer = find_peer_node(*peer_list, ip, port_str);
        if (peer == NULL)
        {
            printf("Unable to request chunk, peer not in list\n");
            return 0;
        }

        if (strlen(identifier) != (IDENT_LENGTH - 1) || !is_hexadecimal(identifier, identifier + IDENT_LENGTH - 1))
        {
            printf("Unable to request chunk, package is not managed\n");
            return 0;
        }

        Bpkg_obj *bpkg_obj = find_bpkg_obj_by_ident(bpkg_list, identifier);
        if (bpkg_obj == NULL)
        {
            printf("Unable to request chunk, package is not managed\n");
            return 0;
        }

        if (strlen(hash) != (HASH_LENGTH) || !is_hexadecimal(hash, hash + HASH_LENGTH))
        {
            printf("Unable to request chunk, chunk hash does not belong to package\n");
            return 0;
        }

        Chunk *chunk = find_chunk_with_hash(bpkg_obj, hash);
        if (chunk == NULL)
        {
            printf("Unable to request chunk, chunk hash does not belong to package\n");
            return 0;
        }

        uint32_t offset = 0;
        if (offset_str)
        {
            if (!is_valid_uint32_t(offset_str, offset_str + strlen(offset_str)))
            {
                printf("Invalid offset value\n");
                return 0;
            }
            offset = (uint32_t)strtoul(offset_str, NULL, 10);
            if (offset != chunk->offset)
            {
                printf("Invalid offset value\n");
                return 0;
            }
        }

        fetch_chunk(ip, port_str, bpkg_obj, chunk, peer_list);
        is_fetching = 0;
    }
    else if (strcmp(command, "QUIT") == 0)
    {
        return 1;
    }
    else
    {
        printf("Invalid Input\n");
    }

    return 0;
}
