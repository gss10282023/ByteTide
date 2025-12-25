#ifndef PHREAD_POOL_H
#define PHREAD_POOL_H
#include <pthread.h>

typedef struct {
    void (*function)(void* arg);
    void *argument;
} thread_task_t;

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t cond;

    pthread_mutex_t another_lock;
    pthread_cond_t notify;
    pthread_t *threads;
    thread_task_t *task_queue;
    int queue_size;
    int queue_capacity;
    int head;
    int tail;
    int shutdown;
    int num_threads;
    int tasks_in_progress;
} thread_pool_t;

// Function to get the number of CPU cores available
int get_cpu_cores();

// Function to create a thread pool
thread_pool_t* thread_pool_create(int queue_capacity);

// Function to add a task to the thread pool
int thread_pool_add_task(thread_pool_t *pool, void (*function)(void*), void *argument);

// Worker thread function
void *thread_worker(void *arg);

// Function to destroy the thread pool
void thread_pool_destroy(thread_pool_t *pool);

#endif
