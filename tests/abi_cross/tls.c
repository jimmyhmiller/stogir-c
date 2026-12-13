// Both sides must agree on the actual thread-local object, its layout
// and initialization, even when one side is in a different shared object.
#ifdef PROVIDER
_Alignas(64) _Thread_local long counter = 41;
__thread long zeros[3];
static _Thread_local long hidden = 10;
_Thread_local const char *message = "hello";

long *tls_address(void) { return &counter; }
void *thread_address(void) { return __builtin_thread_pointer(); }
long update(void) {
    static _Thread_local long local = 3;
    return ++counter + ++zeros[1] + ++hidden + ++local + message[1];
}
#else
#include <pthread.h>
extern _Thread_local long counter;
extern _Thread_local long zeros[3];
extern long *tls_address(void);
extern void *thread_address(void);
extern long update(void);

static void *worker(void *unused) {
    if (thread_address() != __builtin_thread_pointer()) return (void *)3;
    if (counter != 41 || zeros[1] != 0 || &counter != tls_address()) return (void *)1;
    if (((unsigned long)&counter & 63) || update() != 159) return (void *)2;
    return 0;
}

int main(void) {
    pthread_t thread;
    void *result;
    if (worker(0)) return 1;
    counter = 60;
    if (pthread_create(&thread, 0, worker, 0)) return 2;
    if (pthread_join(thread, &result) || result) return 3;
    if (counter != 60 || zeros[1] != 1 || update() != 181) return 4;
    return 0;
}
#endif
