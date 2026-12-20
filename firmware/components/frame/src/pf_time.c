#include "pf_time.h"

#include <errno.h>
#include <time.h>
#include <unistd.h>

#ifdef ESP_PLATFORM
#include "esp_pthread.h"
#endif

uint32_t pf_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)((uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000);
}

void pf_sleep_ms(uint32_t ms) { usleep(ms * 1000); }

void pf_sign_init(pf_sign *s)
{
    s->on = false;
    pthread_mutex_init(&s->lock, NULL);
#ifdef __APPLE__
    pthread_cond_init(&s->cond, NULL);
#else
    /* Not the normal clock: it jumps by years when the frame learns the time. */
    pthread_condattr_t a;
    pthread_condattr_init(&a);
    pthread_condattr_setclock(&a, CLOCK_MONOTONIC);
    pthread_cond_init(&s->cond, &a);
    pthread_condattr_destroy(&a);
#endif
}

void pf_sign_give(pf_sign *s)
{
    pthread_mutex_lock(&s->lock);
    s->on = true;
    pthread_cond_signal(&s->cond);
    pthread_mutex_unlock(&s->lock);
}

bool pf_sign_wait(pf_sign *s, uint32_t ms)
{
    uint32_t start = pf_ms();
    pthread_mutex_lock(&s->lock);
    while (!s->on) {
        uint32_t gone = pf_ms() - start;
        if (gone >= ms) break;
        uint32_t left = ms - gone;
        struct timespec t;
#ifdef __APPLE__
        t = (struct timespec){ (time_t)(left / 1000), (long)(left % 1000) * 1000000 };
        pthread_cond_timedwait_relative_np(&s->cond, &s->lock, &t);
#else
        clock_gettime(CLOCK_MONOTONIC, &t);
        t.tv_sec += (time_t)(left / 1000);
        t.tv_nsec += (long)(left % 1000) * 1000000;
        if (t.tv_nsec >= 1000000000) {
            t.tv_sec++;
            t.tv_nsec -= 1000000000;
        }
        pthread_cond_timedwait(&s->cond, &s->lock, &t);
#endif
    }
    bool was = s->on;
    s->on = false;
    pthread_mutex_unlock(&s->lock);
    return was;
}

bool pf_start_thread(const char *name, size_t stack, void *(*run)(void *), void *arg)
{
    pthread_t t;
#ifdef ESP_PLATFORM
    esp_pthread_cfg_t cfg = esp_pthread_get_default_config();
    cfg.stack_size = stack;
    cfg.thread_name = name;
    if (esp_pthread_set_cfg(&cfg)) return false;
#else
    (void)name;
    (void)stack;
#endif
    if (pthread_create(&t, NULL, run, arg)) return false;
    pthread_detach(t);
    return true;
}
