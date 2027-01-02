/* The socket that accept() returns inherits the options of the listening one */
#include "net.h"
int main (void)
{
  struct sockaddr_in a;
  struct timeval tv = { 1 }, got = { 0 };
  int on = 1, inl = 0;
  socklen_t len = sizeof got, ilen = sizeof inl;
  INIT;
  int l = server (SOCK_STREAM, &a), c = socket (AF_INET, SOCK_STREAM, 0);
  setsockopt (l, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  setsockopt (l, SOL_SOCKET, SO_OOBINLINE, &on, sizeof on);
  connect (c, (struct sockaddr *) &a, sizeof a);
  int s = accept (l, NULL, NULL);
  getsockopt (s, SOL_SOCKET, SO_RCVTIMEO, &got, &len);
  getsockopt (s, SOL_SOCKET, SO_OOBINLINE, &inl, &ilen);
  printf ("%s: SO_RCVTIMEO is %ld s, SO_OOBINLINE is %d, expected 1 and 1\n", got.tv_sec == 1 && inl ? "ok" : "BUG", (long) got.tv_sec, inl);
}
