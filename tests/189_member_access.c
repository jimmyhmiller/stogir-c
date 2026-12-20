/* Equal leaf types, including offset zero, need the containing record.
   The overlap cases are genuine aliases and must still read the write. */
typedef struct { unsigned x, y; } Data;
typedef struct { unsigned x, y; } Stamp;
typedef struct { unsigned x, y; } Tick;
typedef struct { unsigned tag; Data data; } Wrapper;
typedef unsigned Alias __attribute__((may_alias));
typedef struct { unsigned x; } One;
typedef struct { unsigned x; } Two;
typedef union { One a; Two b; } Both;
typedef struct { unsigned x; } Left;
typedef struct { unsigned x; } Right;
typedef union { struct { unsigned pad; Left l; } a; Right r[2]; } Indirect;
typedef struct Page Page;
struct Page { unsigned n; Page *dirty, *next; };
typedef struct { Page *dirty; } Cache;
typedef struct { Page *current; unsigned count; } State;
#define KEEP __attribute__((noinline))

KEEP unsigned distinct(Data *p, Stamp *q, unsigned n) {
    p->x = n;
    q->x = 13;
    return p->x;
}
KEEP unsigned repeated(Data *p, Stamp *q, Tick *r, unsigned n) {
    p->y = n;
    q->x = 13;
    r->y = 14;
    return p->y;
}
static inline __attribute__((always_inline)) void stamp(Stamp *q, unsigned n) {
    q->x = n;
}
KEEP unsigned inlined(Data *p, Stamp *q, unsigned n) {
    p->x = n;
    stamp(q, 13);
    return p->x;
}
KEEP unsigned shared(Data *p, Data *q, unsigned n) {
    p->x = n;
    q->x = 13;
    return p->x;
}
KEEP unsigned embedded(Wrapper *p, Data *q, unsigned n) {
    p->data.x = n;
    q->x = 13;
    return p->data.x;
}
KEEP unsigned byte_read(Data *p, Stamp *q, unsigned n) {
    p->x = n;
    q->x = 13;
    return *(unsigned char *)p;
}
KEEP unsigned raw_read(Data *p, Stamp *q, unsigned n) {
    p->x = n;
    q->x = 13;
    return *(unsigned *)p;
}
KEEP unsigned later(Data *p, Stamp *q, unsigned *r, unsigned n) {
    p->x = n;
    q->x = 13;
    *r = 14;
    return p->x;
}
KEEP unsigned alias_type(Data *p, Alias *q, unsigned n) {
    p->x = n;
    *q = 13;
    return p->x;
}
KEEP unsigned cast(Data *p, void *q, unsigned n) {
    p->x = n;
    ((Stamp *)q)->x = 13;
    return p->x;
}
KEEP unsigned overlap(One *p, Two *q, unsigned n) {
    p->x = n;
    q->x = 13;
    return p->x;
}
KEEP unsigned variant(Both *p, Two *q, unsigned n) {
    p->a.x = n;
    q->x = 13;
    return p->a.x;
}
KEEP unsigned array_overlap(Left *p, Right *q, unsigned n) {
    p->x = n;
    q->x = 13;
    return p->x;
}
KEEP unsigned changed(Data *p, Stamp *q, volatile unsigned *r, unsigned n) {
    p->x = n;
    q->x = 13;
    *r = 14;
    return p->x;
}
KEEP unsigned if_changed(Data *p, Stamp *q, unsigned *r, unsigned n) {
    p->x = n;
    if (n & 1) q->x = 13;
    else *r = 14;
    return p->x;
}
KEEP unsigned restore(Data *p, Stamp *q, unsigned n) {
    p->x = n;
    q->x = 13;
    p->x = n;
    return *(unsigned *)q;
}
/* The access patterns of luaE_extendCI and sqlite3PcacheDirtyList. */
KEEP void extend(State *s, Page *fresh) {
    s->current->next = fresh;
    fresh->dirty = s->current;
    fresh->next = (Page *)0;
    ++s->count;
}
KEEP Page *dirty(Cache *c) {
    for (Page *p = c->dirty; p; p = p->next) p->dirty = p->next;
    return c->dirty;
}

int main(void) {
    Data d = {0};
    Stamp s = {0};
    Tick t = {0};
    Wrapper w = {0};
    Both u = {0};
    Indirect v = {0};
    if (distinct(&d, &s, 42) != 42 || s.x != 13) return 1;
    if (repeated(&d, &s, &t, 43) != 43 || t.y != 14) return 2;
    if (inlined(&d, &s, 44) != 44 || s.x != 13) return 3;
    if (shared(&d, &d, 42) != 13 || embedded(&w, &w.data, 42) != 13) return 4;
    if (byte_read(&d, &s, 0x01010101) != 1 || raw_read(&d, &s, 42) != 42) return 5;
    if (later(&d, &s, &d.x, 42) != 14 || alias_type(&d, &d.x, 42) != 13) return 6;
    if (cast(&d, &s, 42) != 42 || changed(&d, &s, &d.x, 42) != 14) return 7;
    if (overlap(&u.a, &u.b, 42) != 13 || variant(&u, &u.b, 42) != 13) return 8;
    if (array_overlap(&v.a.l, &v.r[1], 42) != 13) return 9;
    if (if_changed(&d, &s, &d.x, 42) != 14 || if_changed(&d, &s, &d.x, 43) != 43) return 10;
    if (restore(&d, &s, 17) != 13 || d.x != 17) return 11;
    Page a = {0}, b = {0}, c = {0};
    State state = {&a, 0};
    extend(&state, &b);
    if (state.count != 1 || b.dirty != &a || a.next != &b || b.next) return 12;
    Cache list = {&a}, empty = {0};
    b.next = &c;
    if (dirty(&empty) || dirty(&list) != &a || a.dirty != &b || b.dirty != &c || c.dirty) return 13;
    return 0;
}
