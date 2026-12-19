// The last round in which something was so, and what was set then.
#include <stdio.h>
#define N 200
#define F __attribute__((noinline))
float a[N]; double d[N]; int x[N]; unsigned char c[N]; short h[N];
F int s1(int n){ int j=-1; for(int i=0;i<n;i++) if(a[i]<0) j=i; return j; }
F int s2(int n){ int j=-1; for(int i=0;i<n;i++) if(d[i]<0) j=i; return j; }
F long s3(int n){ long j=-5; for(int i=n-1;i>=0;i--) if(x[i]==3) j=i*2+7; return j; }
F int s4(int n,int k){ int j=-1,q=0; for(int i=0;i<n;i++){ if(c[i]==k) j=i; else q=i+1; } return j*1000+q; }
F int *s5(int n,int k){ int *p=0; for(int i=0;i<n;i++) if(x[i]>k) p=&x[i]; return p; }
F int s6(int n,int k){ int j=-1,s=0; for(int i=0;i<n;i++){ s+=h[i]; if(h[i]>k && x[i]!=2) j=i; } return j*31+s; }
F int s7(int n){ int j=-1; for(int i=0;i<n;i++) if(a[i]<0) j=77; return j; }
F int s8(int n){ int j=-1; for(int i=0;i<n;i++) if(x[i]>j) j=i; return j; }
F short s9(int n){ short j=-1; for(int i=0;i<n;i++) if(c[i]&1) j=(short)i; return j; }
F int s10(int n){ int j=-1; for(int i=0;i<n;i++){ if(h[i]==4) j=i; h[i]+=1; } return j; }
int main(void){ unsigned r=1;
 for(int n=0;n<N;n+=(n<70?1:17)) for(int k=0;k<9;k++){
  for(int i=0;i<N;i++){ r=r*1103515245+12345; int v=(r>>16)%(k*13+2); a[i]=v?i:-1; d[i]=v==1?-2:3; x[i]=v; c[i]=v; h[i]=v-3; }
  int *p=s5(n,k); printf("%d %d: %d %d %ld %d %ld %d %d %d %d %d\n",n,k,s1(n),s2(n),s3(n),s4(n,k),p?(long)(p-x):-1,s6(n,k),s7(n),s8(n),s9(n),s10(n)); } }
