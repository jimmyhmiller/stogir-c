// One call, named by CALL, whose work the compiler could do itself.
typedef __SIZE_TYPE__ size_t;
void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
int bcmp(const void *, const void *, size_t);
size_t strlen(const char *);
int strcmp(const char *, const char *);
int strncmp(const char *, const char *, size_t);
double pow(double, double);
float powf(float, float);

#define memcpy_ void f(char *p, char *q) { memcpy(p, q, 16); }
#define memmove_ void f(char *p, char *q) { memmove(p, q, 16); }
#define memset_ void f(char *p) { memset(p, 0, 16); }
#define memcmp_ int f(char *p, char *q) { return memcmp(p, q, 8) == 0; }
#define bcmp_ int f(char *p, char *q) { return bcmp(p, q, 8) == 0; }
#define strlen_ size_t f(void) { return strlen("four"); }
#define strcmp_ int f(void) { return strcmp("one", "two") == 0; }
#define strncmp_ int f(void) { return strncmp("one", "two", 2) == 0; }
#define pow_ double f(double x) { return pow(x, 2.0); }
#define powf_ float f(float x) { return powf(x, 2.0f); }
// Nobody asks for the answer, but it may not be the library's.
#define unread_ void f(char *p, char *q) { memcmp(p, q, 8); }

CALL
