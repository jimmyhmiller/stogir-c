// GNU initializers for flexible arrays. A zero sentinel occupies an
// entire element even when it produces no explicit scalar stores.
struct action { long val; int err; const char *name; };
struct hook { long id; struct action actions[]; };
struct hook pair = { .id = 1, .actions = { { 7, 4, "seven" }, {} } };
struct hook single = { 2, { {} } };
struct hook sparse = { .actions = { [3] = {} } };
struct hook partial = { .actions = { { 8 } } };
struct hook none = { .id = 5 };
struct text { long id; char type; char name[]; };
struct text text = { .name = "abcdefghi" };

extern int printf(const char *, ...);

const struct hook *local(void) {
    static const struct hook saved = { .actions = { { 3 }, {}, {} } };
    return &saved;
}

int main(void) {
    const struct hook *p = local();
    printf("%ld %s %d %d %ld %d %s\n", pair.actions[0].val,
           pair.actions[0].name, pair.actions[1].name == 0,
           single.actions[0].err, sparse.actions[3].val,
           partial.actions[0].name == 0, text.name);
    printf("%ld %d %d %ld %ld\n", p->actions[0].val, p->actions[1].err,
           p->actions[2].name == 0, none.id, (long)sizeof(pair));
    printf("%ld %ld %ld %ld %ld %ld\n",
           (long)__builtin_object_size(&pair, 0),
           (long)__builtin_object_size(pair.actions, 1),
           (long)__builtin_object_size(&pair.actions[1], 0),
           (long)__builtin_object_size(sparse.actions, 0),
           (long)__builtin_object_size(text.name, 1),
           (long)__builtin_object_size(&text, 0));
    return 0;
}
