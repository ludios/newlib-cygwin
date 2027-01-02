/* SO_RCVTIMEO also limits accept(), and SO_SNDTIMEO connect() */
#include "net.h"
static void alarmed (int s) { }
int main (void)
{
  struct sockaddr_in a, far = { .sin_family = AF_INET, .sin_port = htons (81), .sin_addr.s_addr = inet_addr ("10.255.255.1") };
  struct timeval tv = { 1 }, got = { 0 };
  struct sigaction sa = { .sa_handler = alarmed };
  socklen_t len = sizeof got;
  INIT;
  sigaction (SIGALRM, &sa, NULL);
  int l = server (SOCK_STREAM, &a), c = socket (AF_INET, SOCK_STREAM, 0);
  setsockopt (l, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  setsockopt (c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
  alarm (5);
  int r = accept (l, NULL, NULL), e = errno;
  printf ("%s: accept() = %d, %s; expected EAGAIN after 1 s, not SIGALRM after 5 s\n", e == EAGAIN ? "ok" : "BUG", r, strerror (e));
  alarm (5);
  r = connect (c, (struct sockaddr *) &far, sizeof far), e = errno;
  printf ("%s: connect() = %d, %s; expected EINPROGRESS after 1 s, not SIGALRM after 5 s\n", e == EINPROGRESS ? "ok" : "BUG", r, strerror (e));
}
