/* bindresvport () for a UDP socket with SO_REUSEADDR fails with EACCES, instead of trying the
   next port, if it comes to one that another program uses without SO_REUSEADDR. */
#include <stdio.h>
#include <errno.h>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/socket.h>
int main ()
{
  struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons (700)};
  int one = 1, i, r = 0, holder = socket (AF_INET, SOCK_DGRAM, 0);
  setvbuf (stdout, NULL, _IONBF, 0);
  if (bind (holder, (struct sockaddr *) &a, sizeof a))
    perror ("bind"), _exit (2);
  for (i = 0; i < 510 && !r; i++)	/* It goes through all the ports below 1024. */
    {
      int s = socket (AF_INET, SOCK_DGRAM, 0);
      setsockopt (s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
      r = bindresvport (s, NULL);
      close (s);
    }
  printf ("%s: port 700 is in use, and call %d of bindresvport returned %d, errno %d, expected 0 from all 510 calls\n", r ? "BUG" : "ok", i, r, r ? errno : 0);
  return 0;
}
