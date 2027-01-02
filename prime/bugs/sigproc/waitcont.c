/* waitpid() doesn't wake up for a continued child, nor with SA_NOCLDSTOP for a stopped one */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>

static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static void alrm (int s) {}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_handler = alrm };
  sigaction (SIGALRM, &sa, NULL);
  int st = -1;

  pid_t pid = fork ();
  if (!pid) for (;;) sleep (1);
  usleep (300000);
  kill (pid, SIGSTOP);
  waitpid (pid, &st, WUNTRACED);
  if (!fork ()) { usleep (500000); kill (pid, SIGCONT); sleep (8); _exit (0); }
  alarm (4);
  errno = 0;
  double t0 = now ();
  pid_t r = waitpid (pid, &st, WCONTINUED);
  double t = now () - t0;
  printf ("%s: waitpid (child, WCONTINUED), when the child continues after 0.5 s, returns %d, status %x after %.1f s (expected %d, status ffff after 0.5 s; an alarm came after 4 s)\n", r == pid && t < 3 ? "ok" : "BUG", r, st, t, pid);
  alarm (0);

  sa.sa_handler = SIG_DFL; sa.sa_flags = SA_NOCLDSTOP;
  sigaction (SIGCHLD, &sa, NULL);
  if (!fork ()) { usleep (500000); kill (pid, SIGSTOP); sleep (8); _exit (0); }
  alarm (4);
  errno = 0; st = -1;
  t0 = now ();
  r = waitpid (pid, &st, WUNTRACED);
  t = now () - t0;
  printf ("%s: with SA_NOCLDSTOP, waitpid (child, WUNTRACED), when the child stops after 0.5 s, returns %d, status %x after %.1f s (expected %d after 0.5 s)\n", r == pid && t < 3 ? "ok" : "BUG", r, st, t, pid);
  alarm (0);
  kill (pid, SIGKILL);
  waitpid (pid, NULL, 0);
  return 0;
}
