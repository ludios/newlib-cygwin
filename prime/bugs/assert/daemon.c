/* Like script(1), this runs a program in a pty. The program starts a daemon,
   whose stderr is a log file, and ends, and the pty is closed.  Later, the
   daemon closes its descriptors of the pty, and then an assertion fails.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <assert.h>
#include <errno.h>
#include <pty.h>
#include <utmp.h>
#include <sys/wait.h>

static void be_daemon (void)
{
  int n, l, k;
  pid_t d;
  signal (SIGHUP, SIG_IGN);
  if ((d = fork ()))
    {
      n = open ("daemon.pid", O_WRONLY | O_CREAT | O_TRUNC, 0600);
      write (n, &d, sizeof d);
      _exit (0);
    }
  setsid ();
  sleep (1);
  n = open ("/dev/null", O_RDWR);
  l = open ("daemon.log", O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0600);
  dup2 (n, 0); dup2 (n, 1); dup2 (l, 2);
  for (k = 3; k < 20; k++)
    close (k);
  write (2, "start. ", 7);
  assert (!"everything is fine");
}

int main (int argc, char **argv)
{
  int m, s, k, l;
  pid_t d = 0, pid;
  char b[1000] = "";
  if (argc > 1)
    be_daemon ();
  setvbuf (stdout, NULL, _IONBF, 0);
  openpty (&m, &s, NULL, NULL, NULL);
  pid = fork ();
  if (!pid)
    {
      close (m);
      login_tty (s);
      execl (argv[0], argv[0], "daemon", NULL);
      _exit (1);
    }
  waitpid (pid, NULL, 0);
  close (s);
  close (m);
  l = open ("daemon.pid", O_RDONLY);
  read (l, &d, sizeof d);
  close (l);
  for (k = 0; k < 60 && kill (d, 0) == 0; k++)
    usleep (100000);
  l = open ("daemon.log", O_RDONLY);
  read (l, b, sizeof b - 1);
  printf ("log file: \"%s\"\n", b);
  if (k == 60 || !strstr (b, "everything"))
    printf ("BUG: after a failed assertion, the daemon %s, and its log file %s the message, expected that it has ended, and the message\n",
	    k == 60 ? "still runs 5 s later" : "has ended", strstr (b, "everything") ? "has" : "lacks");
  else
    printf ("ok: the daemon has ended, and its log file has the message\n");
  if (k == 60)
    {
      kill (d, SIGKILL);
      sleep (2);
      printf ("2 s after SIGKILL, it %s\n", kill (d, 0) ? "has ended" : "still runs");
    }
}
