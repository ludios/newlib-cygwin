/* system() must restore sa_flags and sa_mask of SIGINT. Runs on Linux, too. */
#include "run.h"
static void hi (int s, siginfo_t *si, void *c) { }
static void h (int s) { }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { 0 }, a, b;
  sa.sa_sigaction = hi; sa.sa_flags = SA_SIGINFO; sigaddset (&sa.sa_mask, SIGUSR1);
  sigaction (SIGINT, &sa, NULL);
  sigaction (SIGINT, NULL, &a); system ("true"); sigaction (SIGINT, NULL, &b);
  int ma = sigismember (&a.sa_mask, SIGUSR1), mb = sigismember (&b.sa_mask, SIGUSR1);
  printf ("%s system() changed SIGINT: sa_flags from 0x%x to 0x%x, SIGUSR1 in sa_mask from %d to %d (expected: no change)\n", a.sa_flags == b.sa_flags && ma == mb ? "ok " : "BUG", a.sa_flags, b.sa_flags, ma, mb);
  /* what that means */
  sa.sa_handler = h; sa.sa_flags = 0; sigaction (SIGINT, &sa, NULL);
  system ("true");
  int pp[2]; pipe (pp); char c; pid_t me = getpid ();
  if (!fork ()) { usleep (500000); kill (me, SIGINT); sleep (2); write (pp[1], "x", 1); _exit (0); }
  int r = read (pp[0], &c, 1);
  printf ("%s read() after system(), while SIGINT arrives: %d (expected: -1, EINTR)\n", r == -1 ? "ok " : "BUG", r);
  return 0;
}
