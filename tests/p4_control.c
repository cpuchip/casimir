/* The P4 compile's planted control: x is unset where a <= 0, which riscv32-esp-elf-gcc at -Os -Wall -Werror must
 * refuse as uninitialized. scripts/p4-compile.sh compiles it expecting that error; if it ever compiles, or fails
 * for another reason, the check is checking nothing. Not a test binary and never linked. */
int p4_control(int a, const int *v);

int p4_control(int a, const int *v)
{
    int x;
    if (a > 0) x = v[0];
    for (int k = 1; k < a; k++) x += v[k];
    return x;
}
