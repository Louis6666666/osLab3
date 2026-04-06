#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <string.h>

typedef struct {
    char *data;
    int size;
    int index;
} task_t;

typedef struct {
    unsigned char *data;
    int size;
    int ready;
} result_t;

#define MAX_TASKS 300000

task_t task_queue[MAX_TASKS];
result_t results[MAX_TASKS];

int task_count = 0;
int task_index = 0;
int done = 0;

pthread_mutex_t queue_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t queue_cond = PTHREAD_COND_INITIALIZER;

pthread_mutex_t result_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t result_cond = PTHREAD_COND_INITIALIZER;





void *worker(void *arg) {
    (void)arg;
    while (1) {
        pthread_mutex_lock(&queue_mutex);

        while (task_index >= task_count && !done) {
            pthread_cond_wait(&queue_cond, &queue_mutex);
        }

        if (task_index >= task_count && done) {
            pthread_mutex_unlock(&queue_mutex);
            break;
        }

        task_t task = task_queue[task_index];
        task_index++;

        pthread_mutex_unlock(&queue_mutex);

        unsigned char *out = malloc(task.size * 2);
        if (out == NULL) {
            perror("malloc");
            exit(1);
        }
        
        int out_size = 0;
        unsigned char prev = task.data[0];
        unsigned char count = 1;
        
        for (int i = 1; i < task.size; i++) {
            unsigned char c = task.data[i];
            
            if (c == prev) {
                count++;
            } else {
                out[out_size] = prev;
                out[out_size + 1] = count;
                out_size += 2;
                
                prev = c;
                count = 1;
            }
        }
        
        out[out_size] = prev;
        out[out_size + 1] = count;
        out_size += 2;

        pthread_mutex_lock(&result_mutex);

        results[task.index].data = out;
        results[task.index].size = out_size;
        results[task.index].ready = 1;

        pthread_cond_signal(&result_cond);
        pthread_mutex_unlock(&result_mutex);

        free(task.data);
    }

    return NULL;
}




int main(int argc, char *argv[]) {

    unsigned char pending_char;
    unsigned char pending_count;
    int has_pending = 0;

    int num_threads = 0;
    int opt;

    while ((opt = getopt(argc, argv, "j:")) != -1) {
        switch (opt) {
            case 'j':
                num_threads = atoi(optarg);
                if (num_threads <= 0) {
                    fprintf(stderr, "Invalid number of jobs\n");
                    exit(1);
               }
               break;
            default:
                fprintf(stderr, "Usage: %s [-j jobs] file...\n", argv[0]);
                exit(1);
        }
    }

    if (optind >= argc) {
       return 0;
    } 

    for (int i = 0; i < MAX_TASKS; i++) {
        results[i].data = NULL;
        results[i].size = 0;
        results[i].ready = 0;
    }

    if (num_threads == 0) {
         num_threads = 1;
    }

    pthread_t threads[num_threads];

    for (int i = 0; i < num_threads; i++) {
         pthread_create(&threads[i], NULL, worker, NULL);
    }    

    

    

    for (int i = optind; i < argc; i++) {
        int fd = open(argv[i], O_RDONLY);
        if (fd < 0) {
            perror("Error opening file");
            exit(1);
        }
    

        char buffer[4096];
        ssize_t bytes;

        while ((bytes = read(fd, buffer, sizeof(buffer))) > 0) {

            char *chunk = malloc(bytes);
            if (chunk == NULL) {
                perror("malloc");
                exit(1);
            }

            memcpy(chunk, buffer, bytes);

            pthread_mutex_lock(&queue_mutex);

            if (task_count >= MAX_TASKS) {
                fprintf(stderr, "Too many tasks\n");
                exit(1);
            }

            task_queue[task_count].data = chunk;
            task_queue[task_count].size = bytes;
            task_queue[task_count].index = task_count;
            task_count++;

            pthread_cond_signal(&queue_cond);
            pthread_mutex_unlock(&queue_mutex);
        
    }

        if (bytes < 0) {
           perror("read");
           exit(1);
        }

        close(fd);
    }

    
    
    pthread_mutex_lock(&queue_mutex);
    done = 1;
    pthread_cond_broadcast(&queue_cond);
    pthread_mutex_unlock(&queue_mutex);

    
    
    
    for (int i = 0; i < task_count; i++) {
    pthread_mutex_lock(&result_mutex);

    while (!results[i].ready) {
        pthread_cond_wait(&result_cond, &result_mutex);
    }

    for (int j = 0; j < results[i].size; j += 2) {
    unsigned char c = results[i].data[j];
    unsigned char cnt = results[i].data[j + 1];
    
        if (!has_pending) {
            pending_char = c;
            pending_count = cnt;
            has_pending = 1;
        } else if (pending_char == c) {
            pending_count += cnt;
        } else {
            write(STDOUT_FILENO, &pending_char, 1);
            write(STDOUT_FILENO, &pending_count, 1);
            
            pending_char = c;
            pending_count = cnt;
        }
    }

    free(results[i].data);

    pthread_mutex_unlock(&result_mutex);
}



if (has_pending) {
    write(STDOUT_FILENO, &pending_char, 1);
    write(STDOUT_FILENO, &pending_count, 1);
}

for (int i = 0; i < num_threads; i++) {
    pthread_join(threads[i], NULL);
}
        

    return 0;

}
    

    

