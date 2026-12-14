int exported_data = 11;
int exported_local = 13;
int exported_apply(int x) { return x * x; }
int exact(void) { return 7; }
extern int exported_entry(int);
extern int check(void);

int main(void)
{
    return exported_entry(1) != 17 || !check();
}
