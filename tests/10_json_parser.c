// Test 10: Real-world C11 program — Recursive-Descent JSON Parser + AST + Pretty Printer
// Exercises structs, unions, enums, tagged pointers, dynamic arrays, recursion, libc, floats, strings.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>

typedef enum {
  J_NULL,
  J_BOOL,
  J_NUM,
  J_STR,
  J_ARR,
  J_OBJ
} JKind;

typedef struct JVal JVal;
typedef struct {
  char *key;
  JVal *val;
} JMember;

struct JVal {
  JKind kind;
  union {
    bool b;
    double num;
    char *str;
    struct { JVal **items; size_t len; size_t cap; } arr;
    struct { JMember *members; size_t len; size_t cap; } obj;
  } as;
};

typedef struct {
  const char *s;
  size_t pos;
} JParser;

static void skip_ws(JParser *p) {
  while (p->s[p->pos] && isspace((unsigned char)p->s[p->pos])) p->pos++;
}

static JVal *jnew(JKind k) {
  JVal *v = (JVal *)calloc(1, sizeof(JVal));
  v->kind = k;
  return v;
}

static JVal *parse_val(JParser *p);

static char *parse_str_raw(JParser *p) {
  p->pos++; // '"'
  size_t cap = 32, len = 0;
  char *buf = (char *)malloc(cap);
  while (p->s[p->pos] && p->s[p->pos] != '"') {
    char c = p->s[p->pos++];
    if (c == '\\' && p->s[p->pos]) {
      char e = p->s[p->pos++];
      switch (e) {
        case 'n': c = '\n'; break;
        case 't': c = '\t'; break;
        case '"': c = '"'; break;
        case '\\': c = '\\'; break;
        default: c = e; break;
      }
    }
    if (len + 2 >= cap) { cap *= 2; buf = (char *)realloc(buf, cap); }
    buf[len++] = c;
  }
  if (p->s[p->pos] == '"') p->pos++;
  buf[len] = '\0';
  return buf;
}

static JVal *parse_val(JParser *p) {
  skip_ws(p);
  char c = p->s[p->pos];
  if (c == 'n' && strncmp(p->s + p->pos, "null", 4) == 0) {
    p->pos += 4;
    return jnew(J_NULL);
  }
  if (c == 't' && strncmp(p->s + p->pos, "true", 4) == 0) {
    p->pos += 4;
    JVal *v = jnew(J_BOOL);
    v->as.b = true;
    return v;
  }
  if (c == 'f' && strncmp(p->s + p->pos, "false", 5) == 0) {
    p->pos += 5;
    JVal *v = jnew(J_BOOL);
    v->as.b = false;
    return v;
  }
  if (c == '"') {
    JVal *v = jnew(J_STR);
    v->as.str = parse_str_raw(p);
    return v;
  }
  if (c == '[') {
    p->pos++;
    JVal *v = jnew(J_ARR);
    skip_ws(p);
    if (p->s[p->pos] == ']') { p->pos++; return v; }
    for (;;) {
      JVal *item = parse_val(p);
      if (v->as.arr.len == v->as.arr.cap) {
        v->as.arr.cap = v->as.arr.cap ? v->as.arr.cap * 2 : 4;
        v->as.arr.items = (JVal **)realloc(v->as.arr.items, v->as.arr.cap * sizeof(JVal *));
      }
      v->as.arr.items[v->as.arr.len++] = item;
      skip_ws(p);
      if (p->s[p->pos] == ',') { p->pos++; continue; }
      if (p->s[p->pos] == ']') { p->pos++; break; }
      break;
    }
    return v;
  }
  if (c == '{') {
    p->pos++;
    JVal *v = jnew(J_OBJ);
    skip_ws(p);
    if (p->s[p->pos] == '}') { p->pos++; return v; }
    for (;;) {
      skip_ws(p);
      char *key = parse_str_raw(p);
      skip_ws(p);
      if (p->s[p->pos] == ':') p->pos++;
      JVal *val = parse_val(p);
      if (v->as.obj.len == v->as.obj.cap) {
        v->as.obj.cap = v->as.obj.cap ? v->as.obj.cap * 2 : 4;
        v->as.obj.members = (JMember *)realloc(v->as.obj.members, v->as.obj.cap * sizeof(JMember));
      }
      v->as.obj.members[v->as.obj.len++] = (JMember){ .key = key, .val = val };
      skip_ws(p);
      if (p->s[p->pos] == ',') { p->pos++; continue; }
      if (p->s[p->pos] == '}') { p->pos++; break; }
      break;
    }
    return v;
  }
  // Number
  char *end = NULL;
  double d = strtod(p->s + p->pos, &end);
  p->pos = (size_t)(end - p->s);
  JVal *v = jnew(J_NUM);
  v->as.num = d;
  return v;
}

static void jprint(const JVal *v) {
  switch (v->kind) {
    case J_NULL: printf("null"); break;
    case J_BOOL: printf("%s", v->as.b ? "true" : "false"); break;
    case J_NUM:  printf("%.2f", v->as.num); break;
    case J_STR:  printf("\"%s\"", v->as.str); break;
    case J_ARR:
      printf("[");
      for (size_t i = 0; i < v->as.arr.len; i++) {
        if (i) printf(",");
        jprint(v->as.arr.items[i]);
      }
      printf("]");
      break;
    case J_OBJ:
      printf("{");
      for (size_t i = 0; i < v->as.obj.len; i++) {
        if (i) printf(",");
        printf("\"%s\":", v->as.obj.members[i].key);
        jprint(v->as.obj.members[i].val);
      }
      printf("}");
      break;
  }
}

static double jsum_nums(const JVal *v) {
  switch (v->kind) {
    case J_NUM: return v->as.num;
    case J_ARR: {
      double s = 0.0;
      for (size_t i = 0; i < v->as.arr.len; i++) s += jsum_nums(v->as.arr.items[i]);
      return s;
    }
    case J_OBJ: {
      double s = 0.0;
      for (size_t i = 0; i < v->as.obj.len; i++) s += jsum_nums(v->as.obj.members[i].val);
      return s;
    }
    default: return 0.0;
  }
}

static void jfree(JVal *v) {
  if (!v) return;
  if (v->kind == J_STR) free(v->as.str);
  else if (v->kind == J_ARR) {
    for (size_t i = 0; i < v->as.arr.len; i++) jfree(v->as.arr.items[i]);
    free(v->as.arr.items);
  } else if (v->kind == J_OBJ) {
    for (size_t i = 0; i < v->as.obj.len; i++) {
      free(v->as.obj.members[i].key);
      jfree(v->as.obj.members[i].val);
    }
    free(v->as.obj.members);
  }
  free(v);
}

int main(void) {
  const char *doc =
    "{\"compiler\":\"stogir-c\",\"version\":1.5,\"compliant\":true,"
    "\"empty\":null,\"scores\":[10,20.5,-3.5,{\"bonus\":100}]}";
  JParser p = { .s = doc, .pos = 0 };
  JVal *root = parse_val(&p);
  jprint(root);
  printf("\nsum=%.2f\n", jsum_nums(root));
  jfree(root);
  return 0;
}
