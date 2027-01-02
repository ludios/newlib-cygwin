/* logwtmp() with an empty name records a logout.  */
#include "ut.h"

int
main (void)
{
  fresh ();
  logwtmp ("pty5", "alice", "example");
  logwtmp ("pty5", "", "");
  char *got = records (WTMP), *want = "pty5:alice:7 pty5::8";
  result (strcmp (got, want), "wtmp after logwtmp (\"pty5\", \"\", \"\")", got,
	  want);
  return 0;
}
