/* rexec() looks for the official name of the host in ~/.netrc, but not for the
   name that the caller used. For "localhost", that is the computer's name. */
#include "rexecd.h"
int main (void)
{
  char got[3000];
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server ();
  netrc ("machine localhost login me password secret\n");
  char *host = "localhost", *h = host;
  call (host, NULL, NULL, got, sizeof got);
  printf ("%s: with \"machine localhost login me password secret\", rexec() to localhost sends %s; expected: me|secret|cmd\n",
	  strcmp (got, "me|secret|cmd") ? "BUG" : "ok", got);
  clean_up ();
  return 0;
}
