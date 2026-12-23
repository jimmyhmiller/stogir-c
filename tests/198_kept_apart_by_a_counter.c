/* a place a loop writes in every round, and what it reads: kept apart by where its counter starts
   and what it stays below, or not */
#include <stdio.h>
#define N 60
struct __attribute__((packed)) odd { int x; };
static int t[N][N];
#define max(a,b) ((a)>=(b)?(a):(b))
/* kept apart by the counter */
__attribute__((noinline)) void a1(int i,int j,int t[N][N]){ for(int k=i+1;k<j;k++) t[i][j]=max(t[i][j],t[i][k]+t[k+1][j]); }
/* k reaches j: not apart */
__attribute__((noinline)) void a2(int i,int j,int t[N][N]){ for(int k=i+1;k<=j;k++) t[i][j]=max(t[i][j],t[i][k]+3); }
/* starts at i itself */
__attribute__((noinline)) void a3(int i,int j,int t[N][N]){ for(int k=i;k<j;k++) t[i][j]+=t[k][j]+1; }
/* the row below: k-1 is i at first */
__attribute__((noinline)) void a4(int i,int j,int t[N][N]){ for(int k=i+1;k<j;k++) t[i][j]+=t[k-1][j]+1; }
/* row[k+1] is row[j] in the last round */
__attribute__((noinline)) void a5(int i,int j,int t[N][N]){ for(int k=i+1;k<j;k++) t[i][j]+=t[i][k+1]+1; }
/* bytes that overlap though the subscripts differ */
__attribute__((noinline)) void a6(int j,int *p){ for(int k=0;k<j;k++) ((struct odd*)((char*)p+4*j-2))->x+= p[k]; }
/* the counter is changed in the loop */
__attribute__((noinline)) void a7(int i,int j,int t[N][N]){ for(int k=i+1;k<j;k++){ t[i][j]+=t[i][k]; if(t[i][k]&1) k++; t[i][j]+=t[i][k]; } }
/* tested at the end: the first round is made whatever k is */
__attribute__((noinline)) void a8(int i,int j,int t[N][N]){ int k=i+1; do { t[i][j]+=t[i][k]+1; k++; } while(k<j); }
int main(void){ unsigned h=0; for(int r=0;r<8;r++) for(int i=0;i<20;i++) for(int j=0;j<30;j++){
 for(int x=0;x<N;x++)for(int y=0;y<N;y++) t[x][y]=(x*31+y*17+r)%101;
 switch(r){case 0:a1(i,j,t);break;case 1:a2(i,j,t);break;case 2:a3(i,j,t);break;case 3:a4(i,j,t);break;case 4:a5(i,j,t);break;case 5:a6(j+1,&t[i][2]);break;case 6:a7(i,j,t);break;case 7:a8(i,j,t);}
 unsigned q=0; for(int x=0;x<N;x++)for(int y=0;y<N;y++) q=q*31+t[x][y]; h=h*33+q; if(i==19&&j==29) printf("%d %u\n",r+1,h);} }
