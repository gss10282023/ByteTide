#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "../../include/phread/phread_pool.h"

// Function to get the number of CPU cores available
int get_cpu_cores()
{
    long nprocs = sysconf(_SC_NPROCESSORS_ONLN); // Get the number of online processors
    if (nprocs < 1)
    {
        perror("sysconf"); // Print error if unable to get number of processors
        return 1; // Default to 1 if unable to determine
    }
    return (int)nprocs;
}

// Function to create a thread pool
thread_pool_t *thread_pool_create(int queue_capacity)
{
    int cores = get_cpu_cores(); // Get the number of CPU cores

    thread_pool_t *pool = malloc(sizeof(thread_pool_t)); // Allocate memory for thread pool
    if (!pool)
    {
        perror("Failed to allocate thread_pool"); // Handle allocation failure
        return NULL;
    }

    // Initialize thread pool structure
    pool->queue_size = 0;
    pool->queue_capacity = queue_capacity;
    pool->head = 0;
    pool->tail = 0;
    pool->shutdown = 0;
    pool->num_threads = cores * 2; // Set number of threads to twice the number of cores
    pool->tasks_in_progress = 0;

    pool->task_queue = malloc(sizeof(thread_task_t) * queue_capacity); // Allocate memory for the task queue
    if (!pool->task_queue)
    {
        perror("Failed to allocate task queue");
        free(pool); // Free previously allocated memory
        return NULL;
    }

    pool->threads = malloc(sizeof(pthread_t) * pool->num_threads); // Allocate memory for threads
    if (!pool->threads)
    {
        perror("Failed to allocate threads array");
        free(pool->task_queue);
        free(pool);
        return NULL;
    }

    // Initialize mutexes and condition variables
    pthread_mutex_init(&pool->lock, NULL);
    pthread_mutex_init(&pool->another_lock, NULL);
    pthread_cond_init(&pool->cond, NULL);
    pthread_cond_init(&pool->notify, NULL);

    // Create worker threads
    for (int i = 0; i < pool->num_threads; i++)
    {
        if (pthread_create(&pool->threads[i], NULL, thread_worker, pool) != 0)
        {
            perror("Failed to create thread");
            free(pool->threads);
            free(pool->task_queue);
            free(pool);
            return NULL;
        }
    }

    return pool;
}

// Function to add a task to the thread pool
int thread_pool_add_task(thread_pool_t *pool, void (*function)(void *), void *argument)
{
    pthread_mutex_lock(&pool->lock); // Lock the mutex

    if (pool->queue_size == pool->queue_capacity)
    {
        pthread_mutex_unlock(&pool->lock); // Unlock if queue is full
        printf("Queue is full\n");
        return -1; // Return error if queue is full
    }

    // Add task to the queue
    pool->task_queue[pool->tail].function = function;
    pool->task_queue[pool->tail].argument = argument;
    pool->tail = (pool->tail + 1) % pool->queue_capacity;
    pool->queue_size++;
    pool->tasks_in_progress++;

    pthread_cond_signal(&pool->cond); // Signal a worker thread
    pthread_mutex_unlock(&pool->lock); // Unlock the mutex
    return 0; // Success
}

// Worker thread function
void *thread_worker(void *arg)
{
    thread_pool_t *pool = (thread_pool_t *)arg;

    while (1)
    {
        pthread_mutex_lock(&pool->lock); // Lock the mutex

        // Wait for tasks
        while (pool->queue_size == 0 && !pool->shutdown)
        {
            pthread_cond_wait(&pool->cond, &pool->lock);
        }

        if (pool->shutdown && pool->queue_size == 0)
        {
            pthread_mutex_unlock(&pool->lock); // Unlock and exit if shutting down
            pthread_exit(NULL);
        }

        // Get task from the queue
        thread_task_t task = pool->task_queue[pool->head];
        pool->head = (pool->head + 1) % pool->queue_capacity;
        pool->queue_size--;

        pthread_mutex_unlock(&pool->lock); // Unlock the mutex

        (*(task.function))(task.argument); // Execute the task

        pthread_mutex_lock(&pool->lock); // Lock the mutex
        pool->tasks_in_progress--;
        if (pool->tasks_in_progress == 0)
        {
            pthread_cond_signal(&pool->notify); // Signal completion of all tasks
        }

        pthread_mutex_unlock(&pool->lock); // Unlock the mutex
    }

    return NULL;
}

// Function to destroy the thread pool
void thread_pool_destroy(thread_pool_t *pool)
{
    pthread_mutex_lock(&pool->lock);
    pool->shutdown = 1;
    pthread_cond_broadcast(&pool->cond); // Notify all threads
    pthread_mutex_unlock(&pool->lock);

    // Join all worker threads
    for (int i = 0; i < pool->num_threads; i++)
    {
        pthread_join(pool->threads[i], NULL);
    }

    // Clean up resources
    free(pool->threads);
    free(pool->task_queue);
    free(pool);
}
