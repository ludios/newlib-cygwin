/* SO_PEERCRED and getpeereid() in a server return whatever the client claims.  The client here doesn't use Cygwin's
   connect(), but does the handshake itself, over TCP, with the secret from the socket's file. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sys/cygwin.h>
#include "u.h"
#include <netinet/in.h>
#include <arpa/inet.h>
int main (void)
{
  START ();
  int s = socket (AF_UNIX, SOCK_STREAM, 0); unlink ("cr"); bind_to (s, "cr"); listen (s, 5);
  pid_t pid = fork ();
  if (!pid)
    {
      char b[200] = "", c, name[300]; unsigned port; DWORD n; struct { int secret[4]; struct ucred cred; } m = { .cred = { 4242, 18, 544 } };
      cygwin_conv_path (CCP_POSIX_TO_WIN_A, "cr", name, sizeof name);
      HANDLE h = CreateFileA (name, GENERIC_READ, 7, NULL, OPEN_EXISTING, 0, NULL); ReadFile (h, b, 199, &n, NULL);
      if (sscanf (b, "!<socket >%u %c %x-%x-%x-%x", &port, &c, m.secret, m.secret + 1, m.secret + 2, m.secret + 3) != 6) printf ("sscanf\n");
      struct sockaddr_in a = { AF_INET, htons (port), { htonl (INADDR_LOOPBACK) } };
      int t = socket (AF_INET, SOCK_STREAM, 0); if (connect (t, (void *) &a, sizeof a)) perror ("connect");
      write (t, &m, sizeof m); read (t, b, 1); sleep (1); _exit (0);
    }
  int c = accept (s, 0, 0); struct ucred cred = { 0 }; socklen_t l = sizeof cred;
  int r = getsockopt (c, SOL_SOCKET, SO_PEERCRED, &cred, &l); uid_t u; gid_t g; getpeereid (c, &u, &g);
  printf ("%s: client is pid %d, uid %u, but SO_PEERCRED says pid %d, uid %u, gid %u, getpeereid() says uid %u, gid %u\n", r == 0 && cred.uid == 18 ? "BUG" : "ok", pid, getuid (), cred.pid, cred.uid, cred.gid, u, g);
  unlink ("cr");
}
