/* Waiting and threads, the same way on the frame and on a computer. */
#pragma once

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>

/* Milliseconds since some moment. Starts over at 0 after 49 days. */
uint32_t pf_ms(void);
void pf_sleep_ms(uint32_t ms);

/* A sign that another thread can wait for. */
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t cond;
    bool on;
} pf_sign;

void pf_sign_init(pf_sign *s);
void pf_sign_give(pf_sign *s);
/* Waits until the sign was given or the time is over, and takes it down. */
bool pf_sign_wait(pf_sign *s, uint32_t ms);

/* The thread runs for ever or until run returns. */
bool pf_start_thread(const char *name, size_t stack, void *(*run)(void *), void *arg);
