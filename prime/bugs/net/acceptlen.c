/* accept () with a negative length, e.g. from a variable that wasn't initialized, overwrites
   the program's stack up to its end, instead of failing with EINVAL. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/mman.h>
#include <sys/wait.h>
int main ()
{
  struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl (INADDR_LOOPBACK)};
  socklen_t l = sizeof a; int st, n = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  int s = socket (AF_INET, SOCK_STREAM, 0), c = socket (AF_INET, SOCK_STREAM, 0);
  bind (s, (struct sockaddr *) &a, l); listen (s, 5); getsockname (s, (struct sockaddr *) &a, &l);
  connect (c, (struct sockaddr *) &a, l);
  unsigned char *peer = mmap (NULL, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  memset (peer, '#', 65536);
  l = -1; errno = 0;
  int r = accept (s, (struct sockaddr *) peer, &l), e = errno;
  for (int i = sizeof a; i < 65536; i++)
    n += peer[i] != '#';
  printf ("%s: accept () with a length of -1 = %d, errno %d, and changed %d bytes behind the %d of a sockaddr_in, expected -1, errno %d (EINVAL), 0 bytes\n",
	  n ? "BUG" : "ok", r, e, n, (int) sizeof a, EINVAL);
  return 0;
}
