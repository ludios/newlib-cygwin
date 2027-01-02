/* One process writes a lot to a pipe in blocking mode, while another one writes
   to it in nonblocking mode.  The reader is slow.  Measure how long a
   nonblocking write() takes. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
static char big[1 << 20];
static double now (void)
{
  struct timespec t;
  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2], st;
  char n[40];
  pipe (p);
  pid_t reader = fork ();
  if (!reader) { close (p[1]); while (read (p[0], big, 30000) > 0) usleep (300000); _exit (0); }
  pid_t writer = fork ();
  if (!writer) { while (1) write (p[1], big, sizeof big); }
  /* On Linux, O_NONBLOCK would also affect the other writer otherwise. */
  sprintf (n, "/proc/self/fd/%d", p[1]);
  int fd = open (n, O_WRONLY);
  fcntl (fd, F_SETFL, O_NONBLOCK);
  double end = now () + 25e3, worst = 0;
  while (now () < end && worst < 250)
    {
      double t = now ();
      write (fd, big, 100);
      t = now () - t;
      if (t > worst) worst = t;
    }
  printf ("%s a nonblocking write() took %.0f ms; expected: it never waits for the reader\n", worst >= 250 ? "BUG" : "ok", worst);
  kill (writer, SIGKILL); kill (reader, SIGKILL);
  waitpid (writer, &st, 0); waitpid (reader, &st, 0);
}
