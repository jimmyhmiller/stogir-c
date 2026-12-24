/* least and greatest over arrays, columns and tables; what is read beside them; short loops */
#include <stdio.h>
#include <limits.h>
#define N 67
static int a[N*8]; static unsigned u[N*8]; static long l[N*8]; static short s[N*8]; static signed char c[N*8];
#define K __attribute__((noinline))
#define max(a,b) ((a)>=(b)?(a):(b))
#define min(a,b) ((a)<(b)?(a):(b))
K int m1(int n,int*a){int m=INT_MIN;for(int k=0;k<n;k++)m=max(m,a[k]);return m;}
K int m2(int n,int*a){int m=a[0];for(int k=0;k<n;k++)if(a[k]<m)m=a[k];return m;}
K unsigned m3(int n,unsigned*a){unsigned m=0;for(int k=0;k<n;k++)m=max(m,a[k]);return m;}
K long m4(int n,long*a){long m=LONG_MAX;for(int k=0;k<n;k++)m=min(m,a[k]);return m;}
K int m5(int n,short*a){int m=-5;for(int k=0;k<n;k++)m=max(m,a[k]);return m;}
K int m6(int n,signed char*a){int m=5;for(int k=0;k<n;k++)m=min(m,a[k]);return m;}
/* columns */
K int m7(int n,int*a){int m=-1000000;for(int k=0;k<n;k++)m=max(m,a[k*7]);return m;}
K unsigned m8(int n,unsigned*a){unsigned m=~0u;for(int k=0;k<n;k++)m=min(m,a[k*7+1]);return m;}
K long m9(int n,long*a){long m=3;for(int k=0;k<n;k++)m=max(m,a[k*5]+a[k*3]);return m;}
/* both at once */
K long m10(int n,int*a){int m=a[0],q=a[0];for(int k=1;k<n;k++){m=max(m,a[k*7]);q=min(q,a[k*7]);}return (long)m*1000003+q;}
/* where it was found, which must not be split */
K int m11(int n,int*a){int m=a[0],at=0;for(int k=1;k<n;k++)if(a[k*7]>m){m=a[k*7];at=k;}return at*1000+m%1000;}
/* read in the loop as well */
K int m12(int n,int*a,int*o){int m=a[0];for(int k=1;k<n;k++){m=max(m,a[k*7]);o[k]=m;}return m;}
K int m13(int n,int*a){int m=0,t=0;for(int k=0;k<n;k++){m=max(m,a[k*7]);t+=m&3;}return m+t*5;}
/* two that meet */
K int m14(int n,int*a){int m=0;for(int k=0;k<n;k++){m=max(m,a[k*7]);m=max(m,a[k*5]-9);}return m;}
/* greater, then lesser: in order */
K int m15(int n,int*a){int m=0;for(int k=0;k<n;k++){m=max(m,a[k*7]);m=min(m,a[k*5]+90);}return m;}
/* down, and by two */
K int m16(int n,int*a){int m=0;for(int k=n;k>0;k-=2)m=max(m,a[k*7]);return m;}
/* compared as signed, kept unsigned */
K unsigned m17(int n,unsigned*a){unsigned m=0x80000000u;for(int k=0;k<n;k++)m=(int)m>=(int)a[k*7]?m:a[k*7];return m;}
/* compared as other than chosen */
K int m18(int n,int*a){int m=0;for(int k=0;k<n;k++)m=(short)m>=(short)a[k*7]?m:a[k*7];return m;}
int main(void){ unsigned x=12345; for(int i=0;i<N*8;i++){x=x*1103515245u+12345u;a[i]=(int)x>>(x&15);u[i]=x*7u;l[i]=((long)x<<31)^(long)(x*77u);l[i]>>=2;if(x&64)l[i]=-l[i];s[i]=(short)(x>>9);c[i]=(signed char)(x>>11);}
 int o[N*8]; for(int n=0;n<=N;n++){ unsigned long h=n; 
#define P(e) h=h*1000003ul+(unsigned long)(e)
 P(m1(n,a));P(m2(n,a));P(m3(n,u));P(m4(n,l));P(m5(n,s));P(m6(n,c));P(m7(n,a));P(m8(n,u));P(m9(n,l));P(m10(n,a));P(m11(n,a));for(int i=0;i<n;i++)o[i]=0;P(m12(n,a,o));for(int i=0;i<n;i++)P(o[i]);P(m13(n,a));P(m14(n,a));P(m15(n,a));P(m16(n,a));P(m17(n,u));P(m18(n,a));printf("%d %lx\n",n,h);} }
