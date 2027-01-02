#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
/* write() waits for space in a full FIFO (or pipe) when a signal arrives, whose handler is
   installed without SA_RESTART. */
static char big[65536];
static void h (int s) { }
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char n[] = "/tmp/fifo-eintr"; int p[2], st;
  for (int fifo = 0; fifo < 2; fifo++)
  {
  pid_t pid = fork ();
  if (!pid)
    {
      if (fifo) {
      unlink (n); mkfifo (n, 0600);
      p[0] = open (n, O_RDONLY | O_NONBLOCK); p[1] = open (n, O_WRONLY);
      } else pipe (p);
      struct sigaction sa = { .sa_handler = h };
      sigaction (SIGALRM, &sa, NULL);
      alarm (1);
      int w; long total = 0;
      while ((w = write (p[1], big, 4096)) > 0) total += w;
      printf ("ok %s: write() returned %d, %s, after %ld bytes\n", fifo ? "FIFO" : "pipe", w, strerror (errno), total);
      _exit (0);
    }
  int i;
  for (i = 0; i < 60 && waitpid (pid, &st, WNOHANG) == 0; i++) usleep (100000);
  if (i == 60) { kill (pid, SIGKILL); waitpid (pid, &st, 0); printf ("BUG %s: write() didn't return within 5 s after the signal; expected: -1 with EINTR\n", fifo ? "FIFO" : "pipe"); }
  }
  unlink (n);
}
