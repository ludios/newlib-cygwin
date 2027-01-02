/* socketpair() listens on a TCP port for a moment, and doesn't check who connects.  Windows uses the ports one after
   another, so another process, also one of another user, can guess the port and get one end of the "pair". */
#include "u.h"
#include <sys/mman.h>
#include <netinet/in.h>
#include <arpa/inet.h>
enum { ROUNDS = 40, TRIES = 40 };
static volatile struct { int ready, port, over, got, stop; } *shared;
static struct sockaddr_in local (int port) { return (struct sockaddr_in) { AF_INET, htons (port), { htonl (INADDR_LOOPBACK) } }; }
static void attacker (void)
{
  for (int i = 1; i <= ROUNDS; i++)
    {
      int fds[TRIES], n; struct sockaddr_in a = local (0);
      for (n = 0; n < TRIES; n++) { fds[n] = socket (AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0); bind (fds[n], (void *) &a, sizeof a); }
      shared->ready = i;
      while (!shared->port) if (shared->stop) _exit (0);
      a = local (shared->port);
      for (n = 0; n < TRIES && shared->over < i; n++) connect (fds[n], (void *) &a, sizeof a);
      while (shared->over < i) ;
      struct pollfd p[TRIES]; char b[20] = "";
      for (int j = 0; j < n; j++) p[j] = (struct pollfd) { fds[j], POLLIN };
      if (poll (p, n, 200) > 0) for (int j = 0; j < n; j++) if (p[j].revents & POLLIN && read (fds[j], b, 19) > 0) { printf ("attacker: received \"%s\"\n", b); shared->got = 1; }
      for (int j = 0; j < TRIES; j++) close (fds[j]);
      shared->port = 0; 
    }
  _exit (0);
}
int main (void)
{
  START ();
  shared = mmap (0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pid_t pid = fork (); if (!pid) attacker ();
  int i, failed = 0;
  for (i = 1; i <= ROUNDS && !shared->got; i++)
    {
      while (shared->ready < i) usleep (1000);
      struct sockaddr_in a = local (0); socklen_t l = sizeof a; int p[2];
      int fd = socket (AF_INET, SOCK_STREAM, 0); bind (fd, (void *) &a, sizeof a); getsockname (fd, (void *) &a, &l);
      shared->port = ntohs (a.sin_port) + 1; /* A guess: what comes after the port that the system has just chosen */
      int r = socketpair (AF_UNIX, SOCK_STREAM, 0, p);
      if (r == 0) { write (p[0], "secret", 6); close (p[1]); } else failed++;
      shared->over = i; 
      while (shared->port) usleep (1000);
      if (r == 0) close (p[0]); close (fd);
    }
  shared->stop = 1;
  printf ("%s: %d socketpair() calls, %d failed, another process has got one end: %s, expected no\n", shared->got ? "BUG" : "ok", i - 1, failed, shared->got ? "yes" : "no");
  kill (pid, SIGKILL);
}
