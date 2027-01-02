/* /proc/PID/cmdline of a process whose argv[0] is empty, and of a zombie, and
   /proc/PID/environ of a process without an environment. (The user's guide says
   that it shows the current one, unlike on Linux.) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>

static void
show (pid_t pid, const char *what, const char *expected, int len)
{
  char buf[1000];
  sprintf (buf, "/proc/%d/cmdline", pid);
  int fd = open (buf, O_RDONLY);
  int n = read (fd, buf, sizeof buf - 1), i;
  close (fd);
  printf ("%s: cmdline of %s: \"", n == len && !memcmp (buf, expected, len) ? "ok" : "BUG", what);
  for (i = 0; i < n; i++)
    printf (buf[i] ? "%c" : "\\0", buf[i]);
  printf ("\", expected \"");
  for (i = 0; i < len; i++)
    printf (expected[i] ? "%c" : "\\0", expected[i]);
  printf ("\"\n");
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      pause ();
      return 0;
    }
  pid_t pid = fork ();
  if (!pid)
    {
      execl ("/proc/self/exe", "", "10", NULL);
      _exit (1);
    }
  sleep (1);
  show (pid, "a process with an empty argv[0]", "\00010", 4);
  kill (pid, SIGKILL);
  sleep (1);
  show (pid, "a zombie", "", 0);
#ifdef __CYGWIN__
  clearenv ();
  char buf[1000];
  int n = read (open ("/proc/self/environ", O_RDONLY), buf, sizeof buf);
  printf ("%s: environ after clearenv(): %d bytes, \"%.*s\", expected 0 bytes\n", n ? "BUG" : "ok", n, n, buf);
#endif
}
