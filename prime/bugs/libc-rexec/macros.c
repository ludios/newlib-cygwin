/* rexec() keeps the macros of ~/.netrc of all earlier calls, and after 16 of
   them, or 4096 bytes, it stops reading the file, so it misses the password. */
#include "rexecd.h"
int main (void)
{
  char got[3000];
  int i;
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server ();
  netrc ("machine 127.0.0.1 login me macdef init\ncd /pub\n\npassword secret\n");
  for (i = 1; i <= 20; i++)
    if (call ("127.0.0.1", NULL, NULL, got, sizeof got)
	|| strcmp (got, "me|secret|cmd"))
      break;
  if (i <= 20)
    printf ("BUG: call %d of rexec() sends %s; expected: me|secret|cmd\n", i, got);
  else
    printf ("ok: all 20 calls of rexec() send me|secret|cmd\n");
  clean_up ();
  return 0;
}
