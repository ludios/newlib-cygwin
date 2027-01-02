/* A Windows program passes a connected socket as stdin and stdout, as inetd or ncat -e do */
#include <winsock2.h>
#include "start.h"
#undef read
int read (int, void *, size_t); int write (int, const void *, size_t);
int fcntl (int, int, ...); int close (int);
#include <errno.h>

int main (int c, char **v)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (c > 1)
    {
      char b[10];
      int r = read (0, b, 10), e = errno;
      if (r < 0) return e;
      return r == 5 && write (1, b, 5) == 5 ? 0 : 99;
    }
  WSADATA d; WSAStartup (0x202, &d);
  SOCKET l = WSASocketA (AF_INET, SOCK_STREAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED);
  SOCKET s = WSASocketA (AF_INET, SOCK_STREAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED), s2;
  struct sockaddr_in a = { AF_INET };
  int len = sizeof a;
  a.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  bind (l, (void *) &a, len); listen (l, 1); getsockname (l, (void *) &a, &len);
  connect (s, (void *) &a, len);
  SOCKET p = accept (l, NULL, NULL);
  send (p, "hello", 5, 0);
  SetHandleInformation ((HANDLE) s, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
  DuplicateHandle (GetCurrentProcess (), (HANDLE) s, GetCurrentProcess (), (HANDLE *) &s2, 0, TRUE, DUPLICATE_SAME_ACCESS);
  int e = start ("child", (HANDLE) s, (HANDLE) s2, GetStdHandle (STD_ERROR_HANDLE));
  printf ("%s: read (0, ...) from the socket fails with errno %d (%s), expected 5 bytes and 0\n", e ? "BUG" : "ok", e, strerror (e));
  return 0;
}
