#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include "../../include/network/server.h"
#include "../../include/network/epoll.h"
#include "../../include/network/packet.h"
#include "../../include/struct/config.h"

int make_socket_non_blocking(int sfd)
{
    int flags = fcntl(sfd, F_GETFL, 0);
    if (flags == -1)
    {
        perror("fcntl F_GETFL");
        return -1;
    }

    flags |= O_NONBLOCK;
    if (fcntl(sfd, F_SETFL, flags) == -1)
    {
        perror("fcntl F_SETFL O_NONBLOCK");
        return -1;
    }
    //  printf("Socket fd %d set to non-blocking mode\n", sfd);
    return 1;
}

int create_and_bind(Config *config)
{
    struct sockaddr_in addr;
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd <= 0)
    {
        perror("Socket create fail");
        return -1;
    }
    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
    {
        perror("setsockopt");
        close(server_fd);
        return -1;
    }

    memset(&addr, 0, sizeof(struct sockaddr_in));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(config->port);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("Bind failed");
        close(server_fd);
        return -1;
    }

    if (listen(server_fd, config->max_peers) < 0)
    {
        perror("Listen failed");
        close(server_fd);
        return -1;
    }
    if (make_socket_non_blocking(server_fd) < 0)
    {
        perror("Fail to make server fd non-blocking");
        return -1;
    }

    return server_fd;
}

void handle_new_connection(int server_fd, int epoll_fd, Peer_node **peer_list)
{
    while (1)
    {
        struct sockaddr_in in_addr = {0};
        socklen_t in_len = sizeof(in_addr);
        int client_fd = accept(server_fd, (struct sockaddr *)&in_addr, &in_len);

        if (client_fd == -1)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
            {
                break;
            }
            else
            {
                perror("accept failed");
                break;
            }
        }

        if (client_fd < 0)
        {
            perror("accept returned invalid fd");
            continue;
        }

        if (make_socket_non_blocking(client_fd) == -1)
        {
            perror("Failed to set client socket to non-blocking");
            close(client_fd);
            continue;
        }

        if (add_socket_to_epoll(epoll_fd, client_fd, EPOLLIN | EPOLLET) == -1)
        {
            perror("Failed to add client socket to server");
            close(client_fd);
            continue;
        };

        //  printf("Accepted connection from %s:%d\n",
        //        inet_ntoa(in_addr.sin_addr), ntohs(in_addr.sin_port));

        uint8_t payload[PAYLOAD_MAX] = {0};
        size_t payload_len = 0;

        struct btide_packet send_packet = create_btide_packet("ACP", payload, payload_len);

        ssize_t nwritten;
        nwritten = send(client_fd, &send_packet, sizeof(send_packet), 0);
        if (nwritten <= 0)
        {
            fprintf(stderr, "could not write entire message to client: socket fd %d\n", client_fd);
            close(client_fd);
            continue;
        }

        // printf("New connection, socket fd is %d, IP is : %s, port : %d\n",
        //       client_fd, inet_ntoa(in_addr.sin_addr), ntohs(in_addr.sin_port));

        Peer_node *new_peer = create_peer_node(client_fd, in_addr);
        new_peer->waiting_for_ack = 1;
        append_peer_list(peer_list, new_peer);
    }
}
