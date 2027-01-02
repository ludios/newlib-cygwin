/* If rexec() can't connect, it doesn't close its socket. */
#include "rexecd.h"
static int count (void)
{
  int n = 0;
  for (int i = 0; i < 256; i++)
    n += fcntl (i, F_GETFD) >= 0;
  return n;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  netrc ("");
  port = htons (512);
  int before = count (), failed = 0;
  char got[100];
  for (int i = 0; i < 10; i++)
    failed += call ("255.255.255.255", "me", "secret", got, sizeof got) < 0;
  int after = count ();
  printf ("%s: %d failed calls of rexec() left %d descriptors open; expected: 0\n",
	  after > before ? "BUG" : "ok", failed, after - before);
  unlink (strcat (strcpy (got, getenv ("HOME")), "/.netrc"));
  rmdir (getenv ("HOME"));
  return 0;
}
