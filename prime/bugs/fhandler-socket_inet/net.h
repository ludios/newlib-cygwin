#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <pthread.h>
#include <time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>

static struct sockaddr_in loopback (void)
{
  struct sockaddr_in a = { 0 };
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  return a;
}
static void die (const char *s) { printf ("%s: %s\n", s, strerror (errno)); exit (2); }
/* A listening or datagram socket on 127.0.0.1, and its address */
static int server (int type, struct sockaddr_in *a)
{
  socklen_t len = sizeof *a;
  int fd = socket (AF_INET, type, 0);
  *a = loopback ();
  if (fd < 0 || bind (fd, (struct sockaddr *) a, sizeof *a)
      || (type == SOCK_STREAM && listen (fd, 50))
      || getsockname (fd, (struct sockaddr *) a, &len))
    die ("server");
  return fd;
}
static void tcp_pair (int pair[2])
{
  struct sockaddr_in a;
  int l = server (SOCK_STREAM, &a);
  pair[0] = socket (AF_INET, SOCK_STREAM, 0);
  if (connect (pair[0], (struct sockaddr *) &a, sizeof a)) die ("connect");
  pair[1] = accept (l, NULL, NULL);
  if (pair[1] < 0) die ("accept");
  close (l);
}
static long long now (void)
{
  struct timespec t;
  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
}
#define INIT setvbuf (stdout, NULL, _IONBF, 0)
/* Does the child end within MS milliseconds?  If so, get its status. */
static int ended (pid_t pid, int ms, int *status)
{
  for (long long end = now () + ms; now () < end; usleep (50000))
    if (waitpid (pid, status, WNOHANG) == pid) return 1;
  return 0;
}
