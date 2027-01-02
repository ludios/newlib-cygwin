/* A session leader ends while another process group is in the foreground of its
   terminal: the system has to send SIGHUP to that group. */
#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <utmp.h>
#endif

static int out;

static void
handler (int sig)
{
  write (out, "H", 1);
}

int
main ()
{
  int p[2], master, slave, status;
  char c = 0;
  pid_t leader, job;
  char name[100];

  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  openpty (&master, &slave, name, NULL, NULL);
  if (!(leader = fork ()))
    {
      close (p[0]);
      close (master);
      login_tty (slave);	/* setsid, TIOCSCTTY, and stdin etc. */
      int go[2];
      pipe (go);
      if (!(job = fork ()))
	{
	  out = p[1];
	  signal (SIGHUP, handler);
	  write (go[1], "x", 1);
	  sleep (20);
	  _exit (0);
	}
      setpgid (job, job);
      signal (SIGTTOU, SIG_IGN);
      if (tcsetpgrp (0, job) || tcgetpgrp (0) != job)
	_exit (1);
      read (go[0], &c, 1);
      write (p[1], &job, sizeof job);
      _exit (0);
    }
  close (slave);
  close (p[1]);
  read (p[0], &job, sizeof job);
  waitpid (leader, &status, 0);
  if (status)
    printf ("setting up failed: 0x%x\n", status);
  struct pollfd pfd = { p[0], POLLIN };
  if (poll (&pfd, 1, 5000) == 1 && read (p[0], &c, 1) == 1 && c == 'H')
    printf ("ok: the foreground job got SIGHUP when the session leader exited\n");
  else
    printf ("BUG: the foreground job got no SIGHUP within 5 s after the session leader exited, expected one\n");
  kill (job, SIGKILL);
}
