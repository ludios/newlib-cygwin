/* si_code for an address above those of programs: nothing is mapped there. */
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
static void h (int s, siginfo_t *si, void *p)
{
  printf ("%s: si_code = %d for %p; expected: SEGV_MAPERR (%d), got %s\n", si->si_code == SEGV_MAPERR ? "ok" : "BUG", si->si_code, si->si_addr, SEGV_MAPERR, si->si_code == SEGV_ACCERR ? "SEGV_ACCERR" : "?");
  _exit (0);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_sigaction = h, .sa_flags = SA_SIGINFO };
  sigaction (SIGSEGV, &sa, NULL);
  return *(volatile int *) 0xffff900000000000;
}
