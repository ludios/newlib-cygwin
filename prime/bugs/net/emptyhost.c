/* gethostbyname ("") and getaddrinfo ("") succeed, and return the computer's own addresses. */
#include <stdio.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/socket.h>
int main ()
{
  struct addrinfo hints = {.ai_socktype = SOCK_STREAM, .ai_family = AF_INET}, *r;
  setvbuf (stdout, NULL, _IONBF, 0);
  struct hostent *h = gethostbyname ("");
  printf ("%s: gethostbyname (\"\") = %s %s, expected NULL\n", h ? "BUG" : "ok", h ? h->h_name : "NULL", h ? inet_ntoa (*(struct in_addr *) h->h_addr_list[0]) : "");
  int e = getaddrinfo ("", "80", &hints, &r);
  printf ("%s: getaddrinfo (\"\") = %d (%s) %s, expected EAI_NONAME (%d)\n", e == EAI_NONAME ? "ok" : "BUG", e, gai_strerror (e),
	  e ? "" : inet_ntoa (((struct sockaddr_in *) r->ai_addr)->sin_addr), EAI_NONAME);
  return 0;
}
