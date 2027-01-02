// What /proc/PID tells about a native Windows program, started from Cygwin.
#include <fcntl.h>
#include <malloc.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static char buf[1 << 20];
static ssize_t get (pid_t pid, const char *name)
{
  char path[64];
  sprintf (path, "/proc/%d/%s", pid, name);
  int fd = open (path, O_RDONLY);
  if (fd < 0) return -1;
  ssize_t n = read (fd, buf, sizeof buf - 1);
  close (fd);
  buf[n < 0 ? 0 : n] = 0;
  return n;
}
static void show (const char *name, ssize_t n)
{
  printf ("  %s (%zd bytes): ", name, n);
  for (ssize_t i = 0; i < n; i++) putchar (buf[i] ? buf[i] : '|');
  putchar ('\n');
}
static long used (void) { struct mallinfo m = mallinfo (); return (long) (m.uordblks + m.hblkhd) / 1024; }
static long field (const char *name) { char *p = strstr (buf, name); return p ? strtoul (p + strlen (name), NULL, 16) : -1; }

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    {
      unsetenv ("TERM");
      int fd = open ("/dev/null", O_RDWR);
      dup2 (fd, 0); dup2 (fd, 1); dup2 (fd, 2);
      chdir ("/cygdrive/c/Windows");
      execl ("/cygdrive/c/Windows/System32/ping.exe", "ping", "-n", "60", "127.0.0.1", NULL);
      _exit (1);
    }
  sleep (1);
  ssize_t n = get (pid, "cmdline");
  show ("cmdline", n);
  printf ("%s cmdline ends with a \\0: expected yes, as on Linux\n", n > 0 && buf[n - 1] == 0 ? "ok" : "BUG");
  show ("cwd", readlink (({ static char p[64]; sprintf (p, "/proc/%d/cwd", pid); p; }), buf, 100));

  n = get (pid, "environ");
  int term = 0;
  for (char *p = buf; p < buf + n; p += strlen (p) + 1)
    if (!strncmp (p, "TERM=", 5)) { term = 1; printf ("  %s\n", p); }
  printf ("%s environ has TERM: %s, expected no\n", term ? "BUG" : "ok", term ? "yes" : "no");

  long a = used ();
  for (int i = 0; i < 200; i++) get (pid, "environ");
  printf ("%s reading environ 200 times: %ld KiB more malloced memory in use\n", used () - a > 200 ? "BUG" : "ok", used () - a);

  signal (SIGUSR2, SIG_IGN);
  get (pid, "status"); long ign1 = field ("SigIgn:");
  signal (SIGUSR2, SIG_DFL); signal (SIGUSR1, SIG_IGN);
  get (pid, "status"); long ign2 = field ("SigIgn:");
  printf ("%s SigIgn in status: %lx and %lx after this process changed its own signals\n", ign1 != ign2 ? "BUG" : "ok", ign1, ign2);
  kill (pid, SIGKILL);
  return 0;
}
