/* waitpid() waits for a child that can't come, as long as there are others */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <sys/wait.h>

static double now (void) { struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void alrm (int s) {}
static pid_t pid;
static volatile int done, r, e;
static void *one (void *a) { r = waitpid (pid, NULL, 0); e = errno; done = 1; return NULL; }
static void *later (void *a) { usleep (300000); return one (a); }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_handler = alrm };
  sigaction (SIGALRM, &sa, NULL);

  pid_t other = fork ();
  if (!other) { sleep (20); _exit (0); }
  setpgid (other, other);
  alarm (3);
  double t = now ();
  r = waitpid (0, NULL, 0); e = errno;
  printf ("%s: waitpid (0) without a child in this process group returns %d, %s after %.1f s (expected -1, ECHILD at once; an alarm came after 3 s)\n", r == -1 && e == ECHILD ? "ok" : "BUG", r, strerror (e), now () - t);
  alarm (0);
  errno = 0;
  r = waitpid (0, NULL, WNOHANG);
  printf ("%s: the same with WNOHANG returns %d, %s (expected -1, ECHILD)\n", r == -1 && errno == ECHILD ? "ok" : "BUG", r, strerror (errno));

  kill (other, SIGKILL);
  waitpid (other, NULL, 0);

  /* Which thread gets the child depends on the system, so try both orders. */
  for (int order = 1; order >= 0; order--)
    {
      pthread_t th;
      done = 0;
      other = fork ();
      if (!other) { sleep (7); _exit (0); }
      pid = fork ();
      if (!pid) { usleep (700000); _exit (0); }
      if (order) { pthread_create (&th, NULL, one, NULL); usleep (300000); }
      else pthread_create (&th, NULL, later, NULL);
      if (waitpid (-1, NULL, 0) != pid) continue;
      for (int i = 0; i < 30 && !done; i++) usleep (100000);
      printf ("%s: another thread has got the child; 3 s later, waitpid (child) %s (expected: has returned -1, ECHILD)\n", done ? "ok" : "BUG", done ? "has returned" : "is still waiting");
      break;
    }
  kill (other, SIGKILL);
  return 0;
}
