/* sigaltstack(): SS_DISABLE afterwards, EPERM on the active stack, EFAULT. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static stack_t a, b;
static int hr, he;
static void handler (int sig) { errno = 0; hr = sigaltstack (&b, NULL); he = errno; }

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  stack_t old, now, off = { .ss_flags = SS_DISABLE };
  a.ss_sp = malloc (65536); a.ss_size = 65536;
  b.ss_sp = malloc (65536); b.ss_size = 65536;
  sigaltstack (&a, NULL);
  sigaltstack (&off, NULL);
  sigaltstack (NULL, &old);
  printf ("%s: ss_flags after SS_DISABLE is %d, expected SS_DISABLE (%d)\n",
	  old.ss_flags == SS_DISABLE ? "ok" : "BUG", old.ss_flags, SS_DISABLE);
  sigaltstack (&a, NULL);
  errno = 0;
  int r = sigaltstack (&old, NULL);	/* restore what was there before */
  int e = errno;
  sigaltstack (NULL, &now);
  printf ("%s: restoring it returned %d (%s), the stack is %s, expected 0 and not in use\n",
	  r == 0 ? "ok" : "BUG", r, strerror (e), now.ss_sp == a.ss_sp ? "still in use" : "not in use");
  sigaltstack (&a, NULL);
  struct sigaction sa;
  memset (&sa, 0, sizeof sa);
  sa.sa_handler = handler;
  sa.sa_flags = SA_ONSTACK;
  sigaction (SIGUSR1, &sa, NULL);
  raise (SIGUSR1);
  printf ("%s: sigaltstack() in a handler on the alternate stack returned %d, errno %d, expected -1, EPERM (%d)\n",
	  hr == -1 && he == EPERM ? "ok" : "BUG", hr, he, EPERM);
  errno = 0;
  r = sigaltstack ((stack_t *) 8, NULL);
  printf ("%s: sigaltstack() with an invalid pointer returned %d, errno %d, expected -1, EFAULT (%d)\n",
	  r == -1 && errno == EFAULT ? "ok" : "BUG", r, errno, EFAULT);
  return 0;
}
