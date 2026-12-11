// expect-error: variable 'y' has incomplete type 'struct nope'
struct nope;
int main(void) { static struct nope y; return 0; }
