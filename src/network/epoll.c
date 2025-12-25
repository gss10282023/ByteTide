#include "../../include/network/epoll.h"


int create_epoll_instance() {
    int epoll_fd = epoll_create1(0);
    if (epoll_fd == -1) {
        perror("Failed to create epoll file descriptor");
        return -1;
    }
    return epoll_fd;
}


int add_socket_to_epoll(int epoll_fd, int fd, uint32_t events) {
  //  printf("Adding fd %d to epoll instance %d with events %u\n", fd, epoll_fd, events);
    struct epoll_event event;
    event.data.fd = fd;
    event.events = events;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, fd, &event) == -1) {
        perror("epoll_ctl: add_socket_to_epoll");
        return -1;
    }
 //   printf("Successfully added fd %d to epoll\n", fd);
    return 1;
}

