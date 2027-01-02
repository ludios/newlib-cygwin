/* login() and logout() replace the record of another session, if it has the
   same ut_id, or if both have none.  The cause is in pututline(), in
   syscalls.cc.  */
#include "ut.h"

int
main (void)
{
  struct utmp u;
  const char *want;
  char *got;

  fresh ();
  /* login() of Linux sets ut_line to the terminal of stdin, so this needs
     pututline() to show what Linux does.  */
  fill (&u, "pty1", "", "alice");
#ifdef __CYGWIN__
  login (&u);
#else
  pututline (&u); endutent ();
#endif
  fill (&u, "pty2", "", "bob");
#ifdef __CYGWIN__
  login (&u);
#else
  pututline (&u); endutent ();
#endif
  got = records (UTMP);
  want = "pty1:alice:7 pty2:bob:7";
  result (strcmp (got, want), "utmp after 2 x login() without ut_id", got, want);

  fresh ();
  append ("pty10", "10", "alice");
  append ("pty100", "10", "bob");
  logout ("pty100");
  got = records (UTMP);
  want = "pty10:alice:7 pty100::8";
  result (strcmp (got, want), "utmp after logout (\"pty100\")", got, want);
  return 0;
}
