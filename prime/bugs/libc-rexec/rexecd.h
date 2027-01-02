/* A tiny rexecd for one connection after another: it reads what rexec() sends,
   and answers with a 0 byte and the line "name|password|command\n". */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <arpa/inet.h>

static pid_t server;
static unsigned short port;	/* in network byte order */

static int get_string (int s, char *buf, int size)
{
  int i = 0;
  while (i < size - 1 && read (s, buf + i, 1) == 1 && buf[i])
    i++;
  buf[i] = 0;
  return i;
}

static void start_server (void)
{
  struct sockaddr_in a = { .sin_family = AF_INET };
  socklen_t len = sizeof a;
  int l = socket (AF_INET, SOCK_STREAM, 0);
  a.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  if (bind (l, (struct sockaddr *) &a, sizeof a) || listen (l, 5)
      || getsockname (l, (struct sockaddr *) &a, &len))
    { perror ("server"); exit (2); }
  port = a.sin_port;
  server = fork ();
  if (!server)
    {
      for (;;)
	{
	  static char num[20], name[1000], pass[1000], cmd[1000], out[3100];
	  int s = accept (l, NULL, NULL);
	  if (s < 0)
	    _exit (1);
	  get_string (s, num, sizeof num);
	  get_string (s, name, sizeof name);
	  get_string (s, pass, sizeof pass);
	  get_string (s, cmd, sizeof cmd);
	  int n = sprintf (out, "%c%s|%s|%s\n", 0, name, pass, cmd);
	  write (s, out, n);
	  close (s);
	}
    }
  close (l);
}

/* Write ~/.netrc in a directory of its own. */
static void netrc (const char *text)
{
  static char dir[] = "/tmp/rexecXXXXXX", file[100];
  if (!file[0])
    {
      mkdtemp (dir);
      setenv ("HOME", dir, 1);
      sprintf (file, "%s/.netrc", dir);
    }
  unlink (file);
  int fd = open (file, O_CREAT | O_WRONLY | O_TRUNC, 0600);
  write (fd, text, strlen (text));
  close (fd);
}

static void clean_up (void)
{
  char file[200];
  snprintf (file, sizeof file, "%s/.netrc", getenv ("HOME"));
  unlink (file);
  rmdir (getenv ("HOME"));
  kill (server, SIGKILL);
  waitpid (server, NULL, 0);
}

/* Call rexec(), and return what the server got. */
static int call (const char *host, char *name, char *pass, char *got, int size)
{
  char *h = (char *) host;
  int n = 0, r;
  int s = rexec (&h, port, name, pass, "cmd", NULL);
  got[0] = 0;
  if (s < 0)
    return -1;
  while (n < size - 1 && (r = read (s, got + n, size - 1 - n)) > 0)
    n += r;
  got[n] = 0;
  if (n && got[n - 1] == '\n')
    got[n - 1] = 0;
  close (s);
  return 0;
}
