/* If a signal handler leaves write() with siglongjmp(), the end of the write
   changes the stack of a function that runs later. */
#include "ser.h"
static sigjmp_buf env;
static void jump (int sig) { siglongjmp (env, 1); }
__attribute__ ((noinline)) static int timed_write (void)
{
  if (sigsetjmp (env, 1))
    return -1;
  alarm (1);
  int n = write (tty, "hello", 5);
  alarm (0);
  return n;
}
__attribute__ ((noinline)) static int next_function (void)
{
  volatile unsigned char stack[16384];
  int changed = 0;
  for (int i = 0; i < sizeof stack; i++)
    stack[i] = 0xaa;
  tcflow (tty, TCOON);
  for (double t = now (); now () < t + 1; )
    ;
  for (int i = 0; i < sizeof stack; i++)
    changed += stack[i] != 0xaa;
  return changed;
}
int main ()
{
  start ();
  signal (SIGALRM, jump);
  tcflow (tty, TCOOFF);
  timed_write ();
  int changed = next_function ();
  printf ("%s: %d bytes of a local array of the next function have changed (expected: 0)\n", changed ? "BUG" : "ok", changed);
  return 0;
}
