// /proc/PID/cmdline of a native Windows program should have the arguments it was started with.
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char *args[] = { "powershell", "-NoProfile", "-Command", "Start-Sleep 20 # a", "x", "\"y z\"", "", "last", NULL };
  pid_t pid = fork ();
  if (!pid)
    {
      int fd = open ("/dev/null", O_RDWR);
      dup2 (fd, 0); dup2 (fd, 1); dup2 (fd, 2);
      execv ("/cygdrive/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe", args);
      _exit (1);
    }
  sleep (2);
  char path[64], buf[4096];
  sprintf (path, "/proc/%d/cmdline", pid);
  int fd = open (path, O_RDONLY);
  ssize_t n = read (fd, buf, sizeof buf - 1);
  printf ("%zd bytes: ", n);
  for (ssize_t i = 0; i < n; i++) putchar (buf[i] ? buf[i] : '|');
  putchar ('\n');
  buf[n] = 0;
  int i = 0, bad = 0;
  for (char *p = buf; p < buf + n; p += strlen (p) + 1, i++)
    if (i > 0 && (i > 7 || strcmp (p, args[i]))) { bad++; printf ("BUG argument %d is <%s>, expected <%s>\n", i, p, i < 8 ? args[i] : "nothing"); }
  if (!bad && i == 8) printf ("ok\n");
  kill (pid, SIGKILL);
  return 0;
}
