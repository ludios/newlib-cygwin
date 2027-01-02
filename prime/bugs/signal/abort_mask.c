/* If a handler leaves abort() with longjmp(), only SIGABRT may be blocked afterwards. */
#include <signal.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static jmp_buf env;
static sigset_t in_handler;
static void handler (int sig) { sigprocmask (SIG_BLOCK, NULL, &in_handler); longjmp (env, 1); }

int main (void)
{
  sigset_t now;
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGABRT, handler);
  if (!setjmp (env))
    abort ();
  sigprocmask (SIG_BLOCK, NULL, &now);
  int h = 0, n = 0;
  for (int i = 1; i < 32; i++)
    if (i != SIGABRT)
      {
	h += sigismember (&in_handler, i);
	n += sigismember (&now, i);
      }
  printf ("%s: %d signals other than SIGABRT are blocked in the handler of abort(), and %d after longjmp(), e.g. SIGINT: %d, expected 0\n",
	  n || h ? "BUG" : "ok", h, n, sigismember (&now, SIGINT));
  return 0;
}
