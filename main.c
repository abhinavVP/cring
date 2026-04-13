#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <stdatomic.h>

struct RingBuffer{
    _Atomic size_t head;
    char _pad1[56];
    _Atomic size_t tail;
    char _pad2[56];
    size_t size;
    size_t mask;
    int buf[];
};

struct RingBuffer* create_buffer(size_t size){
    struct RingBuffer* rb = malloc(sizeof(struct RingBuffer) + sizeof(int)*size);
    if (!rb) return NULL;

    rb->size = size;
    rb->head = 0;
    rb->tail = 0;
    rb->mask = size - 1;

    return rb;
}

void destroy_buffer(struct RingBuffer* rb){
    free(rb);
}

void rb_write(struct RingBuffer* rb, int value){
    atomic_fetch_add(&rb->head, 1);
    int index = rb->head++ & rb->mask;
    rb->buf[index] = value;
}

int rb_read(struct RingBuffer* rb){
    if (rb->tail >= rb->head) return -1;
    return rb->buf[rb->tail++ & rb->mask];
}



void* reader(void* arg){
    struct RingBuffer* rb = (struct RingBuffer*)arg;

    while(1){
        int popped = rb_read(rb);
        if (popped == -1){
            printf("no new values");
            sleep(1);
            continue;
        }

        printf("%d\n", popped);
    }
}

void* writer(void* arg){
    struct RingBuffer* rb = (struct RingBuffer*)arg;
    // sleep(1);
    for (int i=0; i<1000000; i++){
        rb_write(rb, i);
    }
}

int main(){
    struct RingBuffer* rb = create_buffer(256);
    pthread_t readerth;
    pthread_t writerth;

    cpu_set_t writer_set, reader_set;

    if(pthread_create(&writerth, NULL, writer, (void*)rb) != 0){
        printf("error creating thread 1\n");
        exit(-1);
    }

    if (pthread_create(&readerth, NULL, reader, (void*)rb) != 0){
        printf("error creating thread 2");
        exit(-1);
    }

    CPU_ZERO(&reader_set);
    CPU_SET(0, &reader_set);
    pthread_setaffinity_np(readerth, sizeof(cpu_set_t), &reader_set);
    
    CPU_ZERO(&writer_set);
    CPU_SET(1, &writer_set);
    pthread_setaffinity_np(writerth, sizeof(cpu_set_t), &writer_set);

    if (pthread_join(readerth, NULL) != 0){
        printf("error joining thread 1\n");
        exit(-1);
    }

    if (pthread_join(writerth, NULL) !=0){
        printf("error joinging thread 2\n");
        exit(-1);
    }

    destroy_buffer(rb);

    return 0;
}