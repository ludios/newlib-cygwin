/* uc_stack in the context that a handler gets must describe a stack. */
#include <signal.h>
#include <stdio.h>
#include <ucontext.h>

static volatile stack_t got;
static void h (int s, siginfo_t *si, void *p) { got = ((ucontext_t *) p)->uc_stack; }
int main (void)
{
  int local;
  struct sigaction sa = { .sa_sigaction = h, .sa_flags = SA_SIGINFO };
  sigaction (SIGUSR1, &sa, NULL);
  raise (SIGUSR1);
  char *low = got.ss_sp, *me = (char *) &local;
  int none = !low && !got.ss_size;	/* Linux: no alternate stack */
  printf ("%s: uc_stack.ss_sp = %p, ss_size = %#zx; a local variable is at %p; expected: ss_sp <= variable < ss_sp + ss_size\n",
	  none || (me >= low && (size_t) (me - low) < got.ss_size && got.ss_size < 1UL << 40) ? "ok" : "BUG", low, got.ss_size, me);
  return 0;
}
