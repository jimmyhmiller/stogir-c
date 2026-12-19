// A call of what only reads gives the same each round, if nothing is written between.
// Some of these write: what they call has to be called as often as it says.
#include <stdio.h>
#include <stdlib.h>
typedef struct t { int v; struct t *l,*r; } t;
int gl, count;
t *mk(int n){ if(!n) return 0; t*x=malloc(sizeof *x); x->l=mk(n-1); x->r=mk(n-1); x->v=n; return x; }
int sum(t*x){ return x? sum(x->l)+sum(x->r)+x->v : 0; }
int even(t*x); int odd(t*x){ return x? even(x->l)+x->v : 1; } int even(t*x){ return x? odd(x->r)-x->v : 2; }
int cnt(t*x){ count++; return x? cnt(x->l)+cnt(x->r)+1 : 0; }
int look(t*x){ return x? look(x->l)+gl : 0; }
__attribute__((noinline)) int a(t*x,int n){ int s=0; for(int i=0;i<n;i++) s=sum(x); return s; }
__attribute__((noinline)) int b(t*x,int n){ int s=0; for(int i=0;i<n;i++) s+=sum(x); return s; }
__attribute__((noinline)) int c(t*x,int n){ int s=0; for(int i=0;i<n;i++) { s+=look(x); gl++; } return s; }
__attribute__((noinline)) int d(t*x,int n){ int s=0; for(int i=0;i<n;i++) { s+=cnt(x); } return s; }
__attribute__((noinline)) int e(t*x,int n){ int s=0; for(int i=0;i<n;i++) { s+=odd(x)*i; if(i==3) x->v++; } return s; }
__attribute__((noinline)) int f(t*x,int n){ int s=0; for(int i=0;i<n;i++) { s+=odd(x)*i+sum(x); } return s; }
__attribute__((noinline)) int g(t*x,int n){ int s=0; for(int i=0;i<n;i++) { x->v=i; s+=sum(x); } return s; }
// Times n once it is out of the loop, of which nothing is left.
int mixed(t*x){ return x? (mixed(x->l)*3)^mixed(x->r)^x->v : 1; }
int told(t*x){ count++; return x? (told(x->l)*3)^told(x->r)^x->v : 1; }
__attribute__((noinline)) int once(t*x,int n){ int s=0; for(int i=0;i<n;i++) s+=mixed(x); return s; }
__attribute__((noinline)) int each(t*x,int n){ int s=0; for(int i=0;i<n;i++) s+=told(x); return s; }
int main(void){ t*x=mk(4); for(int n=0;n<7;n++) printf("%d %d %d %d %d %d %d %d %d %d\n",a(x,n),b(x,n),c(x,n),d(x,n),e(x,n),f(x,n),g(x,n),once(x,n),each(x,n),count); }
