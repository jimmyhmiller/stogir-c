// expect-error: incompatible type: cannot convert 'struct B' to 'struct A'
// expect-error: incompatible type: cannot convert 'int' to 'struct A'
struct A { int x; }; struct B { int x; };
int main(void) { struct B b = {1}; struct A a = b; struct A c = 5; return a.x + c.x; }
