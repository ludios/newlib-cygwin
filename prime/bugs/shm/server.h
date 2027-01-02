/* Starts cygserver for a test, and stops it at the end. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t server;

static void stop_server (void)
{
  if (server > 0)
    {
      kill (server, SIGTERM);
      for (int i = 0; i < 50 && waitpid (server, NULL, WNOHANG) == 0; i++)
	usleep (100000);
      kill (server, SIGKILL);
      waitpid (server, NULL, WNOHANG);
      server = 0;
    }
}

static int server_died (void)
{
  int status;
  if (server > 0 && waitpid (server, &status, WNOHANG) == server)
    {
      server = 0;
      return status ?: 1;
    }
  return 0;
}

/* A process that once failed to reach cygserver never tries again, so
   children do the waiting. */
static void start_server_args (const char *config, const char *a1, const char *a2)
{
#ifdef __CYGWIN__
  if (getenv ("NOSERVER")) return;
  server = fork ();
  if (server == 0)
    {
      if (config)
	execl ("/usr/sbin/cygserver", "cygserver", "-f", config, "-E", "-Y", a1, a2, NULL);
      else
	execl ("/usr/sbin/cygserver", "cygserver", "-E", "-Y", a1, a2, NULL);
      _exit (127);
    }
  for (int i = 0; i < 100; i++)
    {
      int status;
      pid_t pid = fork ();
      if (pid == 0)
	_exit (shmget (0x7fabcdef, 1, 0) == -1 && errno == ENOSYS ? 1 : 0);
      waitpid (pid, &status, 0);
      if (status == 0)
	return;
      usleep (100000);
    }
  printf ("cygserver doesn't start\n");
  stop_server ();
  exit (3);
#endif
}

static void start_server (const char *config)
{
  start_server_args (config, NULL, NULL);
}
