/* Anybody can send to a datagram socket, whatever the permissions of its file are: Windows tells everybody the port. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sys/cygwin.h>
#include "u.h"
#include <netinet/in.h>
#include <arpa/inet.h>
struct table { DWORD n; struct { DWORD addr, port, pid; } row[]; };
DWORD WINAPI GetExtendedUdpTable (void *, DWORD *, BOOL, ULONG, int, ULONG);
static void stranger (DWORD winpid)
{
  static char buf[1 << 20]; DWORD size = sizeof buf; struct table *t = (struct table *) buf; GetExtendedUdpTable (t, &size, 0, AF_INET, 1, 0);
  for (int i = 0; i < t->n; i++) if (t->row[i].pid == winpid) { struct sockaddr_in a = { AF_INET, t->row[i].port, { htonl (INADDR_LOOPBACK) } }; sendto (socket (AF_INET, SOCK_DGRAM, 0), "forged", 6, 0, (void *) &a, sizeof a); }
  _exit (0);
}
int main (void)
{
  START (); char b[20] = ""; int s = socket (AF_UNIX, SOCK_DGRAM, 0); unlink ("private"); bind_to (s, "private"); chmod ("private", 0);
  struct sockaddr_un a = un ("private"); int r = sendto (socket (AF_UNIX, SOCK_DGRAM, 0), "x", 1, 0, (void *) &a, sizeof a), e = errno;
  printf ("after chmod (0), sendto() the name of the socket: %d (%s)\n", r, err (r < 0 ? e : 0));
  DWORD winpid = cygwin_internal (CW_CYGWIN_PID_TO_WINPID, getpid ()); if (!fork ()) stranger (winpid);
  r = poll (&(struct pollfd) { s, POLLIN }, 1, 3000) == 1 ? recv (s, b, 19, 0) : 0;
  printf ("%s: then the server received \"%s\" from a process that can't read the file, expected nothing\n", r > 0 ? "BUG" : "ok", b); unlink ("private");
}
