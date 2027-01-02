/* Starts a cygserver of our own, and helps with semaphores. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/sem.h>
#include <sys/wait.h>
#include <unistd.h>

union semun { int val; struct semid_ds *buf; unsigned short *array; };

static pid_t server;
static const char *server_option;	/* One more option for it */

static void
stop_server (void)
{
  if (server > 0)
    {
      kill (server, SIGKILL);
      waitpid (server, NULL, 0);
    }
}

/* On Linux, this does nothing. */
static void
start_server (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
#ifdef __CYGWIN__
  char name[64], buf[4096];
  snprintf (name, sizeof name, "/tmp/cygserver%d.log", (int) getpid ());
  int fd = open (name, O_CREAT | O_TRUNC | O_RDWR | O_APPEND, 0600);
  server = fork ();
  if (!server)
    {
      dup2 (fd, 1);
      dup2 (fd, 2);
      execl ("/usr/sbin/cygserver", "cygserver", "-e", "-Y",
	     server_option, (char *) 0);
      _exit (127);
    }
  for (int i = 0; i < 100; i++)
    {
      ssize_t n = pread (fd, buf, sizeof buf - 1, 0);
      buf[n > 0 ? n : 0] = 0;
      if (strstr (buf, "Initialization complete"))
	{
	  close (fd);
	  unlink (name);
	  return;
	}
      usleep (100000);
    }
  printf ("cygserver did not start: %s\n", buf);
  exit (2);
#endif
}

static int
op (int id, int num, int n, int flags)
{
  struct sembuf s = { num, n, flags };
  return semop (id, &s, 1);
}

static int
get (int id, int num, int cmd)
{
  return semctl (id, num, cmd);
}
