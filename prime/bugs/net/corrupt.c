/* gethostbyname2 () compares an unsigned variable with < 0, so it doesn't notice a
   malformed DNS answer, and uses an address 4 GB behind the message. A thread plays
   the DNS server. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <netdb.h>
#include <resolv.h>
#include <arpa/inet.h>
#include <sys/socket.h>

static int s;
static void *server (void *arg)
{
  unsigned char b[1024]; struct sockaddr_in c; socklen_t l = sizeof c;
  while (recvfrom (s, b, sizeof b, 0, (struct sockaddr *) &c, &l) > 0)
    {
      /* One A record, but the header promises two, and garbage follows. */
      b[2] = 0x84; b[3] = 0x80; b[7] = 2; b[11] = 0;
      memcpy (b + 30, "\xc0\x0c\0\1\0\1\0\0\0\x3c\0\4\xc0\0\2\1PPPPPPPPPPPPPPPP", 32);
      sendto (s, b, 62, 0, (struct sockaddr *) &c, l);
    }
  return NULL;
}
int main ()
{
  struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl (INADDR_LOOPBACK)};
  socklen_t l = sizeof a; pthread_t t;
  setvbuf (stdout, NULL, _IONBF, 0);
#ifdef __CYGWIN__
  FILE *f = fopen ("/etc/resolv.conf", "w");	/* or else, Cygwin asks Windows */
  fputs ("nameserver 127.0.0.1\n", f); fclose (f);
#endif
  s = socket (AF_INET, SOCK_DGRAM, 0);
  bind (s, (struct sockaddr *) &a, l); getsockname (s, (struct sockaddr *) &a, &l);
  pthread_create (&t, NULL, server, NULL);
  res_init ();
#ifdef __CYGWIN__
  unlink ("/etc/resolv.conf");
#endif
  _res.nsaddr_list[0] = a; _res.nscount = 1;
  errno = 0;
  struct hostent *h = gethostbyname2 ("www.old.test", AF_INET);
  int e = errno, he = h_errno;
  printf ("%s: malformed answer: gethostbyname2 returned %s, h_errno %d (%s), errno %d, expected NULL and h_errno %d or %d\n",
	  !h && (he == TRY_AGAIN || he == NO_RECOVERY) ? "ok" : "BUG", h ? h->h_name : "NULL", he, hstrerror (he), e, TRY_AGAIN, NO_RECOVERY);
  return 0;
}
