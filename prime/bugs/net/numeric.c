/* gethostbyname (), gethostbyname2 () and getaddrinfo () don't understand all the notations
   of IPv4 addresses that inet_aton () does, or gethostbyname () takes them for another one. */
#include <stdio.h>
#include <string.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/socket.h>
int main ()
{
  const char *t[] = {"10.0.0.1", "010.0.0.1", "127.1", "127.0.1"};
  struct addrinfo hints = {.ai_socktype = SOCK_STREAM, .ai_family = AF_INET}, *r;
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 4; i++)
    {
      struct in_addr a; char want[20], got[3][20] = {"failure", "failure", "failure"};
      inet_aton (t[i], &a); strcpy (want, inet_ntoa (a));
      struct hostent *h = gethostbyname (t[i]);
      if (h)
	strcpy (got[0], inet_ntoa (*(struct in_addr *) h->h_addr_list[0]));
      if ((h = gethostbyname2 (t[i], AF_INET)))
	strcpy (got[1], inet_ntoa (*(struct in_addr *) h->h_addr_list[0]));
      if (!getaddrinfo (t[i], NULL, &hints, &r))
	strcpy (got[2], inet_ntoa (((struct sockaddr_in *) r->ai_addr)->sin_addr));
      int ok = !strcmp (got[0], want) && !strcmp (got[1], want) && !strcmp (got[2], want);
      printf ("%s: \"%s\": gethostbyname %s, gethostbyname2 %s, getaddrinfo %s, expected %s, as inet_aton\n", ok ? "ok" : "BUG", t[i], got[0], got[1], got[2], want);
    }
  return 0;
}
