#ifndef EPOLL_H
#define EPOLL_H

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <errno.h>

int create_epoll_instance();
int add_socket_to_epoll(int epoll_fd, int sfd, uint32_t event_type);

#endif // EPOLL_H
