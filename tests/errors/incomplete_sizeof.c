// expect-error: invalid application of 'sizeof' to an incomplete type 'struct nope'
struct nope;
int main(void) { return (int)sizeof(struct nope); }
