/* gethostbyname2 () treats every record of a DNS answer that is no CNAME as an address,
   e.g. the DNAME that servers send before the CNAME they made from it, or a TXT. A
   thread plays the DNS server. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <netdb.h>
#include <resolv.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/wait.h>

static int s, texts;
static unsigned char *p;
static void rr (int name, int type, int len, const void *data)
{
  unsigned char h[] = {0xc0 | name >> 8, name, type >> 8, type, 0, 1, 0, 0, 0, 60, len >> 8, len};
  memcpy (p, h, 12); memcpy (p + 12, data, len); p += 12 + len;
}
static void *server (void *arg)
{
  unsigned char b[1024]; struct sockaddr_in c; socklen_t l = sizeof c; int n;
  while ((n = recvfrom (s, b, sizeof b, 0, (struct sockaddr *) &c, &l)) > 0)
    {
      /* The question: www.old.test, at 12; old.test is at 16, test at 20. */
      b[2] = 0x84; b[3] = 0x80; b[11] = 0; p = b + 30;
      if (texts)
	{
	  rr (12, 1, 4, "\xc0\x00\x02\x01");
	  for (int i = 0; i < texts; i++)
	    rr (12, 16, 2, "\1x");
	  b[7] = texts + 1;
	}
      else
	{
	  rr (16, 39, 10, "\3new\4test\0");		  /* old.test DNAME new.test */
	  int target = p + 12 - b;
	  rr (12, 5, 10, "\3www\3new\xc0\x14");		  /* www.old.test CNAME www.new.test */
	  rr (target, 1, 4, "\xc0\x00\x02\x01");	  /* www.new.test A 192.0.2.1 */
	  b[7] = 3;
	}
      sendto (s, b, p - b, 0, (struct sockaddr *) &c, l);
    }
  return NULL;
}
static void query ()
{
  struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl (INADDR_LOOPBACK)};
  socklen_t l = sizeof a; pthread_t t; char **q;
  s = socket (AF_INET, SOCK_DGRAM, 0);
  bind (s, (struct sockaddr *) &a, l); getsockname (s, (struct sockaddr *) &a, &l);
  pthread_create (&t, NULL, server, NULL);
  res_init ();
  _res.nsaddr_list[0] = a; _res.nscount = 1;
  struct hostent *h = gethostbyname2 ("www.old.test", AF_INET);
  if (!h)
    {
      printf ("gethostbyname2 failed: %s\n", hstrerror (h_errno)); exit (2);
    }
  printf ("name: %s, addresses:", h->h_name);
  for (q = h->h_addr_list; *q; q++)
    if (q - h->h_addr_list < 4)
      printf (" %s", inet_ntoa (*(struct in_addr *) *q));
  printf (" (%d)\n", (int) (q - h->h_addr_list));
  if (!texts)
    {
      int ok = q - h->h_addr_list == 1 && !strcmp (h->h_name, "www.new.test")
	       && !memcmp (h->h_addr_list[0], "\xc0\x00\x02\x01", 4);
      printf ("%s: with a DNAME, got %s %s, expected www.new.test 192.0.2.1\n", ok ? "ok" : "BUG",
	      h->h_name, inet_ntoa (*(struct in_addr *) h->h_addr_list[0]));
    }
  /* Use the heap */
  for (int i = 0; i < 1000; i++)
    free (malloc (i * 8));
  exit (q - h->h_addr_list != 1);
}
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
#ifdef __CYGWIN__
  FILE *f = fopen ("/etc/resolv.conf", "w");	/* or else, Cygwin asks Windows */
  fputs ("nameserver 127.0.0.1\n", f); fclose (f);
#endif
  int st;
  if (!fork ())
    query ();
  wait (&st);
  texts = 65;
  if (!fork ())
    query ();
  wait (&st);
  printf ("%s: with an A and %d TXT records, the process ended with status 0x%x, expected 0\n", st ? "BUG" : "ok", texts, st);
#ifdef __CYGWIN__
  unlink ("/etc/resolv.conf");
#endif
  return 0;
}
