/* getnameinfo () is declared with socklen_t lengths (32 bits), but defined with size_t.
   The 6th argument, servlen, is on the stack, and the upper half of its 64 bits is
   whatever was there, so the length is not respected. */
#include <stdio.h>
#include <string.h>
#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>
int main ()
{
  struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons (12345), .sin_addr.s_addr = htonl (INADDR_LOOPBACK)};
  char host[100], serv[32];
  setvbuf (stdout, NULL, _IONBF, 0);
  memset (serv, '#', sizeof serv);
  /* An earlier call with many arguments uses the same place on the stack, as usual. */
  printf ("buffers: %p %p %p %p %p\n", &a, host, serv, serv + 32, host + 100);
  int e = getnameinfo ((struct sockaddr *) &a, sizeof a, host, sizeof host, serv, 2, NI_NUMERICHOST | NI_NUMERICSERV);
  int n = 0;
  while (n < 32 && serv[n] != '#')
    n++;
  printf ("%s: getnameinfo with servlen 2 for port 12345 wrote %d bytes, and returned \"%s\", expected at most 2 bytes and EAI_OVERFLOW\n",
	  n <= 2 && e == EAI_OVERFLOW ? "ok" : "BUG", n, gai_strerror (e));
  return 0;
}
