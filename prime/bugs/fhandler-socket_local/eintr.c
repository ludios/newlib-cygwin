/* A signal during accept()'s handshake makes accept() fail with ECONNABORTED, and the client gets ECONNREFUSED.
   The handshake takes longer if the client gets little CPU time, so the clients have a low priority here. */
#include "u.h"
static volatile int signals;
static void on_alarm (int s) { signals++; }
int main (void)
{
  START ();
  int s = socket (AF_UNIX, SOCK_STREAM, 0), ok = 0, aborted = 0, busy = sysconf (_SC_NPROCESSORS_ONLN), n = 0; unlink ("ei"); bind_to (s, "ei"); listen (s, 50);
  pid_t server = getpid (), pids[100];
  for (int i = 0; i < busy && i < 32; i++)
    if (!(pids[n++] = fork ())) { for (double end = now () + 15000; now () < end;); _exit (0); }
  for (int i = 0; i < 4; i++)
    if (!(pids[n++] = fork ()))
      {
	nice (19);
	for (;;) { int fd = socket (AF_UNIX, SOCK_STREAM, 0); if (connect_to (fd, "ei")) { printf ("client: connect: %s\n", strerror (errno)); _exit (1); } close (fd); }
      }
  struct sigaction sa = { .sa_handler = on_alarm }; sigaction (SIGALRM, &sa, 0); /* no SA_RESTART */
  struct itimerval it = { { 0, 20000 }, { 0, 20000 } }; setitimer (ITIMER_REAL, &it, 0);
  for (double end = now () + 15000; now () < end && !aborted && ok < 2500;)
    {
      int c = accept (s, 0, 0);
      if (c >= 0) ok++, close (c); else if (errno != EINTR) { aborted++; printf ("accept: %s\n", strerror (errno)); }
    }
  sleep (1);
  printf ("%s: %d signals, %d connections accepted, %d lost, expected none\n", aborted ? "BUG" : "ok", signals, ok, aborted);
  for (int i = 0; i < n; i++) kill (pids[i], SIGKILL);
  unlink ("ei");
}
