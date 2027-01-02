/* Starts a cygserver of our own. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/cygwin.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <unistd.h>
#include <windows.h>

static pid_t server;
static char server_log[64];

static void
stop_server (void)
{
  if (server > 0)
    {
      kill (server, SIGKILL);
      waitpid (server, NULL, 0);
    }
  if (!getenv ("KEEPLOG"))
    unlink (server_log);
}

/* Starts it with two more arguments (or NULL). */
static void
start_server (const char *arg1, const char *arg2)
{
  char buf[4096];
  setvbuf (stdout, NULL, _IONBF, 0);
  snprintf (server_log, sizeof server_log, "/tmp/cygserver%d.log", (int) getpid ());
  int fd = open (server_log, O_CREAT | O_TRUNC | O_RDWR | O_APPEND, 0600);
  server = fork ();
  if (!server)
    {
      dup2 (fd, 1);
      dup2 (fd, 2);
      execl ("/usr/sbin/cygserver", "cygserver", "-e", "-Y", arg1, arg2, (char *) 0);
      _exit (127);
    }
  for (int i = 0; i < 100; i++)
    {
      int ended = waitpid (server, NULL, WNOHANG) == server;
      ssize_t n = pread (fd, buf, sizeof buf - 1, 0);
      buf[n > 0 ? n : 0] = 0;
      if (!ended && strstr (buf, "Initialization complete"))
	{
	  close (fd);
	  usleep (300000);
	  return;
	}
      if (ended)
	break;
      usleep (100000);
    }
  printf ("cygserver did not start: %s\n", buf);
  exit (2);
}

static void
show_log (void)
{
  char buf[4096];
  int fd = open (server_log, O_RDONLY);
  ssize_t n = pread (fd, buf, sizeof buf - 1, 0);
  buf[n > 0 ? n : 0] = 0;
  close (fd);
  printf ("cygserver's log: %s\n", buf);
}
