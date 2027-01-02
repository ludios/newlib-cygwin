/* hstrerror () returns NULL for NETDB_INTERNAL, 0, and unknown values. */
#include <stdio.h>
#include <string.h>
#include <netdb.h>
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  /* Ordinary calls that set h_errno to NETDB_INTERNAL */
  char name[300]; memset (name, 'a', 299); name[299] = 0;
  struct hostent *h = gethostbyname (name);
  printf ("gethostbyname of a name with 299 letters: %s, h_errno %d\n", h ? "found" : "NULL", h_errno);
  h = gethostbyname2 ("", AF_INET);
  printf ("gethostbyname2 (\"\"): %s, h_errno %d\n", h ? "found" : "NULL", h_errno);
  for (int i = -1; i < 6; i++)
    printf ("%s: hstrerror (%d) = %s, expected a string\n", hstrerror (i) ? "ok" : "BUG", i, hstrerror (i) ?: "NULL");
  return 0;
}
