/* memcpy, memmove and memset of few bytes, as many as are known: done in place at
   every level. Each address is given once; what lies around stays; and a move over
   its own source reads all of it first. */
#include <string.h>
#include <stdio.h>
unsigned char A[300],B[300],C[300];static unsigned s=7;static int calls;
static void fill(void){for(int i=0;i<300;i++){s=s*1103515245+12345;A[i]=C[i]=s>>16;s=s*1103515245+12345;B[i]=s>>16;}}
static unsigned char*at(unsigned char*p){calls++;return p;}
static long bad;
static void same(const char*w,int n){for(int i=0;i<300;i++)if(A[i]!=C[i]){bad++;printf("WRONG %s %d at %d\n",w,n,i);return;}}
#define ONE(n) for(int o=0;o<9;o++){ \
 fill();for(int i=0;i<n;i++)C[20+o+i]=B[31+i];calls=0;if(memcpy(at(A+20+o),at(B+31),n)!=A+20+o||calls!=2)bad++,puts("WRONG result");same("memcpy",n); \
 fill();for(int i=0;i<n;i++)C[20+o+i]=B[31+i];__builtin_memcpy(A+20+o,B+31,n);same("builtin memcpy",n); \
 fill();{unsigned char t[80];for(int i=0;i<n;i++)t[i]=C[24+i];for(int i=0;i<n;i++)C[20+o+i]=t[i];}memmove(A+20+o,A+24,n);same("memmove",n); \
 fill();{unsigned char t[80];for(int i=0;i<n;i++)t[i]=C[24+i];for(int i=0;i<n;i++)C[20+o+i]=t[i];}__builtin_memmove(A+20+o,A+24,n);same("builtin memmove",n); \
 fill();for(int i=0;i<n;i++)C[20+o+i]=0;memset(at(A+20+o),0,n);same("memset 0",n); \
 fill();for(int i=0;i<n;i++)C[20+o+i]=0xA5;memset(A+20+o,0xFA5,n);same("memset",n); \
 fill();for(int i=0;i<n;i++)C[20+o+i]=255;__builtin_memset(A+20+o,-1,n);same("memset -1",n);}
int main(){
ONE(1)ONE(2)ONE(3)ONE(4)ONE(5)ONE(6)ONE(7)ONE(8)ONE(9)ONE(10)ONE(11)ONE(12)ONE(13)ONE(15)ONE(16)ONE(17)ONE(23)ONE(24)ONE(31)ONE(32)ONE(33)ONE(47)ONE(48)ONE(63)ONE(64)ONE(65)
 fill();memcpy(A,B,0);same("none",0);
 float f=1.5f;unsigned u;memcpy(&u,&f,4);double d=-2.25;unsigned long l;memcpy(&l,&d,sizeof d);struct{char c[3];short h;}x={"ab",7},y;memcpy(&y,&x,sizeof y);
 if(u!=0x3fc00000||l!=0xc002000000000000ul||y.h!=7||y.c[1]!='b')bad++,puts("WRONG value");
 printf("%ld wrong\n",bad);return bad!=0;}
