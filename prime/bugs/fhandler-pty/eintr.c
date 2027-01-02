/* A signal handler that was installed without SA_RESTART has to end a write() that waits, e.g. after Ctrl+S */
#include "pt.h"
int main (void)
{
  start ();
  write (m, "\023", 1); usleep (100000);	/* Ctrl+S */
  int *r = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      struct sigaction sa = { .sa_handler = on_alarm };
      sigaction (SIGALRM, &sa, NULL);
      alarm (1);
      r[0] = write (s, "hello\n", 6);
      r[1] = errno;
      _exit (0);
    }
  int st = wait_ms (pid, 4000);
  if (st == -1) result (true, "write() still waits 3 s after the signal (expected: -1, %s)", strerror (EINTR));
  else result (r[0] != -1 || r[1] != EINTR, "write(): %d, %s (expected: -1, %s)", r[0], strerror (r[1]), strerror (EINTR));
}
