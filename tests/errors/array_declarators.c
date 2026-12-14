// expect-error: array qualifiers require the outermost dimension of a parameter
// expect-error: static array parameter needs a minimum size
// expect-error: array element cannot have function type
// expect-error: array element has incomplete type
// expect-error: function cannot return an array or function
void nested(int rows[4][const 2]);
void missing(int data[static *]);
typedef int callback(void);
callback callbacks[5];
int matrix[4][];
int invalid(void)[2];
