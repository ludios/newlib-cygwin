/* Starts a cygserver of our own (on Linux, it does nothing). */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __CYGWIN__
#define _KERNEL 1		/* For MSG_INFO */
#endif
#include <sys/msg.h>

static pid_t server;
static const char *server_config;	/* Lines of cygserver.conf */
static char server_log[64];	/* Is kept if this is set to something */

static void
stop_server (void)
{
  if (server > 0)
    {
      kill (server, SIGKILL);
      waitpid (server, NULL, 0);
    }
}

static int
try_server (char *buf, size_t size)
{
  buf[0] = 0;
#ifdef __CYGWIN__
  char name[64], conf[64];
  snprintf (name, sizeof name, "/tmp/cygserver%d.log", (int) getpid ());
  snprintf (conf, sizeof conf, "/tmp/cygserver%d.conf", (int) getpid ());
  int fd = open (conf, O_CREAT | O_TRUNC | O_RDWR, 0600);
  if (server_config)
    write (fd, server_config, strlen (server_config));
  close (fd);
  fd = open (name, O_CREAT | O_TRUNC | O_RDWR | O_APPEND, 0600);
  server = fork ();
  if (!server)
    {
      dup2 (fd, 1);
      dup2 (fd, 2);
      execl ("/usr/sbin/cygserver", "cygserver", "-e", "-Y", "-f", conf,
	     getenv ("SRVDEBUG") ? "-d" : NULL, (char *) 0);
      _exit (127);
    }
  for (int i = 0; i < 100; i++)
    {
      int ended = waitpid (server, NULL, WNOHANG) == server;
      ssize_t n = pread (fd, buf, size - 1, 0);
      buf[n > 0 ? n : 0] = 0;
      if (ended || strstr (buf, "Initialization complete"))
	{
	  close (fd);
	  if (*server_log)
	    strcpy (server_log, name);
	  else if (!getenv ("SRVDEBUG"))
	    unlink (name);
	  unlink (conf);
	  usleep (300000);
	  return !ended;
	}
      usleep (100000);
    }
  return 0;
#else
  return 1;
#endif
}

static void
start_server (void)
{
  char buf[4096];
  setvbuf (stdout, NULL, _IONBF, 0);
  if (!try_server (buf, sizeof buf))
    {
      printf ("cygserver did not start: %s\n", buf);
      exit (2);
    }
}
