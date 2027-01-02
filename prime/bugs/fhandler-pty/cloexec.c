/* A program with a close-on-exec master starts a Windows program, and then closes the master */
#include "pt.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  m = posix_openpt (O_RDWR | O_NOCTTY | O_CLOEXEC); grantpt (m); unlockpt (m);
  s = open (ptsname (m), O_RDWR | O_NOCTTY | O_CLOEXEC);
  pid_t w = fork ();
  if (w == 0)
    {
      int f = open ("/dev/null", O_RDWR);
      dup2 (f, 0); dup2 (f, 1); dup2 (f, 2);
#ifdef __CYGWIN__
      setenv ("PATH", "/bin:/cygdrive/c/Windows/System32", 1);
      execlp ("ping", "ping", "-n", "4", "127.0.0.1", NULL);
#else
      execlp ("sleep", "sleep", "3", NULL);
#endif
      _exit (1);
    }
  pid_t r = fork ();
  if (r == 0) { char c; close (m); read (s, &c, 1); _exit (0); }
  close (s); usleep (1000000);
  double t = now ();
  close (m);
  int st = wait_ms (r, 8000);
  t = now () - t;
  bool ended = waitpid (w, NULL, WNOHANG) == w;
  result (t > 2000, "a program that reads the slave %s %.0f ms after the master was closed%s (expected: 0 ms)", st == -1 ? "still waits" : "gets the hangup", t,
	  ended ? ", and the Windows program has ended" : "");
  kill (w, SIGKILL);
  _exit (0);
}
