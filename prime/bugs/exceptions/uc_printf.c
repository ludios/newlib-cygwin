/* makecontext() with a function that saves its arguments in the stack area
   that the ABI reserves for them above the return address, such as printf(). */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <ucontext.h>
#include <unistd.h>

static char mem[65536 * 2 + 64] __attribute__ ((aligned (64)));
static int sum;
static void __attribute__ ((noinline)) add (int n, ...)
{
  va_list ap;
  va_start (ap, n);
  while (n--)
    sum += va_arg (ap, int);
  va_end (ap);
}

static void try (const char *name, int which)
{
  pid_t pid = fork ();
  if (!pid)
    {
      ucontext_t c, back;
      memset (mem, 0x55, sizeof mem);
      getcontext (&c);
      c.uc_stack.ss_sp = mem;
      c.uc_stack.ss_size = sizeof mem - 64;
      c.uc_link = &back;
      switch (which)
	{
	case 0: makecontext (&c, (void (*) (void)) printf, 1, ""); break;
	case 1: makecontext (&c, (void (*) (void)) add, 1, 0); break;
	case 2: makecontext (&c, (void (*) (void)) add, 3, 2, 3, 4); break;
	case 3: makecontext (&c, (void (*) (void)) add, 4, 3, 3, 4, 5); break;
	}
      swapcontext (&back, &c);
      int over = 0;
      for (int i = 0; i < 64; i++)
	over += mem[sizeof mem - 64 + i] != 0x55;
      if (over)
	printf ("BUG: %s: %d bytes behind the end of the stack were overwritten\n", name, over);
      else
	printf ("ok: %s: returned to uc_link\n", name);
      _exit (5);
    }
  int st;
  waitpid (pid, &st, 0);
  if (WIFEXITED (st) && WEXITSTATUS (st) == 5)
    return;
  printf ("BUG: %s: the child died with status 0x%x when the function returned; expected: goes on at uc_link\n", name, st);
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try ("printf with 1 argument", 0);
  try ("variadic function with 1 argument", 1);
  try ("variadic function with 3 arguments", 2);
  try ("variadic function with 4 arguments", 3);
  return 0;
}
