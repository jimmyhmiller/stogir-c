// expect-error: member access into incomplete type 'struct opaque'
struct opaque;
int f(struct opaque *o) { return o->length; }
int main(void) { return 0; }
