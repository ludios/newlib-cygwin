/* One thread polls a listening socket, another one accepts connections.  The
   clients send nothing, so poll() must not report a new connection as readable. */
#include "net.h"
#define N 40
#define ROUNDS 20
static int l;
static volatile int stop;
static void *poller (void *x)
{
  while (!stop) { struct pollfd p = { l, POLLIN }; poll (&p, 1, 100); }
  return NULL;
}
int main (void)
{
  struct sockaddr_in a;
  pthread_t t;
  int bad = 0, told = 0, c[N], s[N];
  INIT;
  l = server (SOCK_STREAM, &a);
  pthread_create (&t, NULL, poller, NULL);
  for (int round = 0; round < ROUNDS; round++)
    {
      for (int i = 0; i < N; i++)
	{
	  c[i] = socket (AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
	  connect (c[i], (struct sockaddr *) &a, sizeof a);
	}
      for (int i = 0; i < N; i++)
	if ((s[i] = accept (l, NULL, NULL)) < 0) die ("accept");
      usleep (50000);
      for (int i = 0; i < N; i++)
	{
	  struct pollfd p = { s[i], POLLIN };
	  if (poll (&p, 1, 0) > 0)
	    {
	      char x;
	      bad++;
	      int n = recv (s[i], &x, 1, MSG_DONTWAIT), e = errno;
	      if (!told++)
		printf ("recv = %d, %s; then poll = %d\n", n, n < 0 ? strerror (e) : "", poll (&p, 1, 0));
	    }
	  close (c[i]); close (s[i]);
	}
    }
  printf ("%s: poll() says POLLIN for %d of %d new connections without data, expected 0\n", bad ? "BUG" : "ok", bad, N * ROUNDS);
  stop = 1;
  pthread_join (t, NULL);
}
