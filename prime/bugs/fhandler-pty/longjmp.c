/* A signal handler that leaves a write() with longjmp, e.g. Ctrl+C in dash during `while :; do echo x; done` */
#include "pt.h"
static sigjmp_buf env;
static void handler (int sig) { siglongjmp (env, 1); }
int main (void)
{
  start ();
  write (m, "\023", 1); usleep (100000);	/* Ctrl+S; or the terminal doesn't read fast enough */
  pid_t a = fork ();
  if (a == 0)
    {
      struct sigaction sa = { .sa_handler = handler };
      sigaction (SIGINT, &sa, NULL);
      if (sigsetjmp (env, 1) == 0)
	write (s, "hello\n", 6);
      sleep (20);
      _exit (0);
    }
  usleep (500000); kill (a, SIGINT); usleep (500000);
  write (m, "\021", 1); usleep (200000);	/* Ctrl+Q */
  pid_t b = fork ();
  if (b == 0) { write (s, "world\n", 6); _exit (0); }
  int st = wait_ms (b, 5000);
  result (st == -1, "write() of another process %s (expected: returns)", st == -1 ? "hangs" : "returns");
  kill (a, SIGKILL);
  _exit (0);
}
