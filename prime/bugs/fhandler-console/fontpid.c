/* In /dev/cons4, an invalid byte detaches an elevated process from its
   console.  Needs ADMIN=1 */
#define main con_main
#include "con.h"
#undef main
static void
test (void)
{
  signal (SIGINT, SIG_IGN);
  sleep (1);
  if (!strcmp (ttyname (0), "/dev/cons4"))
    {
      int n = write (1, "a\xff" "b", 3), m = write (1, "x", 1);
      report ("%s: %s: write (1, \"a\\xff" "b\", 3) = %d, then write (1, \"x\", 1)"
	      " = %d, and GetConsoleWindow () = %p (expected: 3, 1, not nil)\n",
	      n == 3 && m == 1 ? "ok" : "BUG", ttyname (0), n, m,
	      GetConsoleWindow ());
    }
  sleep (4);
}
int
main (int argc, char **argv)
{
  if (getenv ("IN_CONSOLE"))
    return con_main (argc, argv);
  for (int i = 0; i < 6; i++)
    {
      if (!fork ())
	return con_main (argc, argv);
      usleep (100000);
    }
  while (wait (NULL) > 0)
    ;
}
