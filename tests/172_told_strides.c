// Steps told only as the program runs: 1, for which there are loops by vectors, and others.
#include <stdio.h>
#include <string.h>
#define N 100
#define F __attribute__((noinline))
float a[3*N],b[3*N]; double d[3*N],e[3*N]; int x[3*N]; unsigned char c[3*N];
F void s1(int n,int k){ for(int i=0;i<n;i++) a[i*k]+=b[i]; }
F void s2(int s,int n,int k){ for(int i=s-1;i<n;i+=k) a[i]+=b[i]; }
F void s3(int n,int k){ for(int i=0;i<n-1;i+=k) a[i]=a[i+k]+b[i]; }
F void s4(int n,long k){ for(long i=0;i<n;i++) d[i*k]=e[i*k]*2+i; }
F int s5(int n,int k){ int s=0; for(int i=0;i<n;i+=k) s+=x[i]; return s; }
F int s6(int n,unsigned k){ int s=0; for(unsigned i=0;i<n;i++) s+=x[i*k]*3; return s; }
F void s7(int n,short k){ for(int i=0;i<n;i++) c[i*k]=c[i*k+1]+1; }
F int s8(int n){ int s=0; for(int k=1;k<6;k++) for(int i=0;i<n;i+=k) s+=x[i]*k; return s; }
F int s9(int n,int k){ int s=0; for(int i=n;i>0;i-=k) s=s*3+x[i]; return s; }
F void s10(int n,int k,int m){ for(int j=0;j<m;j++) for(int i=0;i<n;i+=k) x[i]+=x[i+j]; }
int main(void){
 for(int n=0;n<N;n+=(n<40?1:13)) for(int k=1;k<4;k++){
  for(int i=0;i<3*N;i++){ a[i]=i*1.25f; b[i]=i%7; d[i]=i; e[i]=i%9; x[i]=i*i%31; c[i]=i*5; }
  s1(n,k); s2(k+1,n,k); s3(n,k); s4(n,k); int r=s5(n,k); r=r*3+s6(n,k); s7(n,k); r=r*5+s8(n); r=r*7+s9(n,k); s10(n,k,3);
  unsigned t=0; for(int i=0;i<3*N;i++) t=t*31+(int)(a[i]*4)*3+(int)d[i]*5+c[i]+x[i]; printf("%d %d %d %u\n",n,k,r,t); } }
