/* If a signal handler leaves read() with siglongjmp(), the read goes on: it
   takes the next input and writes to the stack of the function that is gone. */
#include "ser.h"
static sigjmp_buf env;
static void jump (int sig) { siglongjmp (env, 1); }
static char old_buffer[64];
__attribute__ ((noinline)) static int timed_read (void)
{
  if (sigsetjmp (env, 1))
    return -1;
  alarm (1);
  int n = read (tty, old_buffer, sizeof old_buffer);
  alarm (0);
  return n;
}
__attribute__ ((noinline)) static int next_function (void)
{
  volatile unsigned char stack[16384];
  int changed = 0;
  for (int i = 0; i < sizeof stack; i++)
    stack[i] = 0xaa;
  write (peer, "hello", 5);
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
  timed_read ();
  int changed = next_function ();
  printf ("%s: %d bytes of a local array of the next function have changed (expected: 0)\n", changed ? "BUG" : "ok", changed);
  printf ("%s: the old buffer got \"%.64s\" (expected: nothing)\n", *old_buffer ? "BUG" : "ok", old_buffer);
  return 0;
}
