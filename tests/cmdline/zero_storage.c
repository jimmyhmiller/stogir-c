unsigned char sparse[1 << 20] = {[1048575] = 0};
unsigned short empty[8] = {};
struct cell { int value; int *link; unsigned count : 3; };
struct cell first = {0, 0, 0};
int *null_pointer = (void *)0;
int uninitialized;

int written[3] = {0, 1};
int *relocated = &written[2];
const int readonly[4] = {0};
double negative_zero = -0.0;
int placed __attribute__((section(".my_data"))) = 0;
