/* Training runtime for the native Stogir call and edge profile, version 1.
 * The compiler emits one descriptor per translation unit. Addresses are used
 * only inside this process. Counts from retired threads are merged eagerly.
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct { uint64_t symbol; uintptr_t address; } Target;
typedef struct { uint64_t unit, length; Target targets[]; } Descriptor;
_Static_assert(sizeof(Target) == 16 && sizeof(Descriptor) == 16, "unexpected profile ABI");

typedef struct {
    uint64_t unit, key, kind, value, outcome, count;
} Entry;
typedef struct { Entry *data; size_t capacity, used; } Table;
typedef struct Thread {
    Table table;
    struct Thread *next;
    atomic_int writing;
} Thread;

static _Thread_local Thread *local;
static _Thread_local int busy;
static pthread_key_t key;
static pthread_mutex_t registry = PTHREAD_MUTEX_INITIALIZER;
static Thread *active;
static Table merged;
static atomic_int closed;
static char *destination;
static char *launch_directory;
static int fork_child;
#ifdef STOGIR_PROFILE_PATH
static const unsigned char link_path[] = {STOGIR_PROFILE_PATH};
#endif

/* A forked process inherits counters, possibly with a writer in flight.
 * Only their owner can safely merge them. An exec starts a fresh image. */
static void after_fork(void) { fork_child = 1; }

static const char *profile_path(const Descriptor *d) {
    const char *path = getenv("STOGIR_PROFILE_FILE");
    if (path && *path) return path;
#ifdef STOGIR_PROFILE_PATH
    (void)d;
    return (const char *)link_path;
#else
    return (const char *)(d->targets + d->length);
#endif
}

static void fail(const char *why) {
    fprintf(stderr, "stogir profile: %s\n", why);
    _Exit(1);
}

static uint64_t hash(const Entry *e) {
    uint64_t x = ((e->key * 0x9e3779b97f4a7c15ULL + e->kind) ^ e->unit) + e->value;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

static Entry *slot(Table *t, const Entry *key) {
    size_t i = hash(key) & (t->capacity - 1);
    for (;;) {
        Entry *e = &t->data[i];
        if (!e->count || (e->unit == key->unit && e->key == key->key &&
                          e->kind == key->kind && e->value == key->value)) return e;
        i = (i + 1) & (t->capacity - 1);
    }
}

static void reserve(Table *t) {
    if (t->used < t->capacity - t->capacity / 4) return;
    if (t->capacity > SIZE_MAX / 2 / sizeof(Entry)) fail("too many distinct sites");
    size_t n = t->capacity ? 2 * t->capacity : 256;
    Table next = {calloc(n, sizeof(Entry)), n, t->used};
    if (!next.data) fail("cannot allocate counters");
    for (size_t i = 0; i < t->capacity; ++i) {
        Entry *e = &t->data[i];
        if (e->count) *slot(&next, e) = *e;
    }
    free(t->data);
    *t = next;
}

/* Disambiguate within the originating unit only. Equal code addresses or
 * targets from other units are recorded as unknown, never guessed. */
static uint64_t resolve(const Descriptor *d, uintptr_t target) {
    uint64_t result = 0;
    for (uint64_t i = 0; i < d->length; ++i) {
        if (d->targets[i].address != target) continue;
        if (result) return 0;
        result = d->targets[i].symbol + 1;
    }
    return result;
}

static void merge(Table *t) {
    for (size_t i = 0; i < t->capacity; ++i) {
        Entry value = t->data[i];
        if (!value.count) continue;
        value.value = value.outcome;
        reserve(&merged);
        Entry *e = slot(&merged, &value);
        if (!e->count) {
            *e = value;
            ++merged.used;
        } else {
            if (value.count > UINT64_MAX - e->count) fail("counter overflow");
            e->count += value.count;
        }
    }
}

static void retire(void *ptr) {
    if (fork_child) return;
    Thread *t = ptr;
    busy = 1;
    pthread_mutex_lock(&registry);
    Thread **it = &active;
    while (*it != t) it = &(*it)->next;
    *it = t->next;
    if (!atomic_load(&closed)) merge(&t->table);
    pthread_mutex_unlock(&registry);
    local = NULL;
    free(t->table.data);
    free(t);
    busy = 0;
}

static int compare(const void *a, const void *b) {
    const Entry *x = a, *y = b;
    if (x->unit != y->unit) return x->unit < y->unit ? -1 : 1;
    if (x->key != y->key) return x->key < y->key ? -1 : 1;
    if (x->kind != y->kind) return x->kind < y->kind ? -1 : 1;
    return (x->outcome > y->outcome) - (x->outcome < y->outcome);
}

/* Close registration and let in-flight writers finish. Keep their TLS valid
 * until pthreads destroys it. No output file becomes visible half written. */
static void save(void) {
    if (fork_child) return;
    busy = 1;
    pthread_mutex_lock(&registry);
    atomic_store(&closed, 1);
    for (Thread *t = active; t; t = t->next) {
        while (atomic_load(&t->writing)) sched_yield();
        merge(&t->table);
    }
    pthread_mutex_unlock(&registry);
    size_t n = 0;
    for (size_t i = 0; i < merged.capacity; ++i) {
        if (merged.data[i].count) merged.data[n++] = merged.data[i];
    }
    if (n) qsort(merged.data, n, sizeof(Entry), compare);
    /* A program (including SQLite's Tcl test harness) may chdir several
     * times. Resolve a relative training path from its startup directory. */
    if (launch_directory) {
        size_t size = strlen(launch_directory) + strlen(destination) + 2;
        char *full = malloc(size);
        if (!full) fail("cannot allocate absolute output path");
        snprintf(full, size, "%s/%s", launch_directory, destination);
        free(launch_directory);
        free(destination);
        destination = full;
    }
    size_t length = strlen(destination) + sizeof(".tmp.XXXXXX");
    char *path = malloc(length);
    if (!path) fail("cannot allocate output path");
    snprintf(path, length, "%s.tmp.XXXXXX", destination);
    int fd = mkstemp(path);
    FILE *file = fd >= 0 ? fdopen(fd, "w") : NULL;
    if (!file) {
        fprintf(stderr, "stogir profile: cannot create %s: %s\n", destination, strerror(errno));
        if (fd >= 0) { close(fd); unlink(path); }
        _Exit(1);
    }
    fputs("stogir-profile 1\n", file);
    for (size_t i = 0; i < n; ++i) {
        const Entry *e = &merged.data[i];
        fprintf(file, "%" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                e->unit, e->key >> 32, e->key & (uint64_t)UINT32_MAX, e->kind, e->outcome, e->count);
    }
    fprintf(file, "end %zu\n", n);
    int failed = ferror(file);
    if (fclose(file) || failed || rename(path, destination)) {
        unlink(path);
        fail("cannot publish profile");
    }
    free(path);
    free(destination);
    free(merged.data);
}

static Thread *register_thread(const Descriptor *d) {
    pthread_mutex_lock(&registry);
    if (atomic_load(&closed)) {
        pthread_mutex_unlock(&registry);
        return NULL;
    }
    if (!destination) {
        destination = strdup(profile_path(d));
        if (!destination) fail("cannot allocate output path");
        if (destination[0] != '/') {
            launch_directory = getcwd(NULL, 0);
            if (!launch_directory) fail("cannot resolve working directory for relative profile path");
        }
        if (pthread_key_create(&key, retire) ||
            pthread_atfork(NULL, NULL, after_fork) || atexit(save))
            fail("cannot initialize profile");
    }
    Thread *t = calloc(1, sizeof(Thread));
    if (!t || pthread_setspecific(key, t)) fail("cannot create thread counters");
    atomic_init(&t->writing, 0);
    t->next = active;
    active = t;
    pthread_mutex_unlock(&registry);
    return t;
}

/* kind 1 = direct call, 2 = indirect call, 3 = branch outcome. A private
 * table keeps the common path independent of the number of other threads. */
__attribute__((visibility("hidden")))
void __stogir_record_v1(const Descriptor *d, uint64_t site, uint64_t kind, uintptr_t value) {
    if (fork_child || busy || atomic_load(&closed)) return;
    int saved_errno = errno;
    busy = 1;
    if (!local) local = register_thread(d);
    Thread *t = local;
    if (t) {
        atomic_store(&t->writing, 1);
        if (!atomic_load(&closed)) {
            Entry item = {d->unit, site, kind, value, value, 1};
            reserve(&t->table);
            Entry *e = slot(&t->table, &item);
            if (!e->count) {
                if (kind == 2) item.outcome = resolve(d, value);
                *e = item;
                ++t->table.used;
            } else if (++e->count == 0) fail("counter overflow");
        }
        atomic_store(&t->writing, 0);
    }
    busy = 0;
    errno = saved_errno;
}

/* The linker concatenates an aligned pointer per instrumented object.
 * Mark even an entirely idle unit. Address lookup is still unit-local.
 * A null anchor keeps the boundary symbols defined for a link in which
 * all training objects were discarded. */
#ifdef __APPLE__
#define UNIT_SECTION "__DATA,__stogir_prf"
extern const Descriptor *units_begin[] __asm("section$start$__DATA$__stogir_prf");
extern const Descriptor *units_end[] __asm("section$end$__DATA$__stogir_prf");
#else
#define UNIT_SECTION "stogir_prf"
extern const Descriptor *units_begin[] __asm("__start_stogir_prf");
extern const Descriptor *units_end[] __asm("__stop_stogir_prf");
#endif
__attribute__((used, section(UNIT_SECTION), aligned(8)))
static const Descriptor *anchor = NULL;

__attribute__((constructor))
static void register_units(void) {
    int found = 0;
    /* The linker provides two distinct boundary symbols, not pointers
     * into a C array whose end can be reached with pointer arithmetic. */
    for (uintptr_t it = (uintptr_t)units_begin; it < (uintptr_t)units_end; it += sizeof(*units_begin)) {
        const Descriptor *d = *(const Descriptor *const *)it;
        if (!d) continue;
        if (destination && strcmp(destination, profile_path(d)) != 0)
            fail("different output paths, set one at link time or with STOGIR_PROFILE_FILE");
        __stogir_record_v1(d, 0, 0, 0);
        found = 1;
    }
    if (!found) fail("no instrumented translation units were linked");
}
