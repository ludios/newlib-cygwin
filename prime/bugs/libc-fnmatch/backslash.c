/* If the pattern ends in a backslash, fnmatch() reads past the end of its
   copies of the pattern and the string, and what it finds there decides. */
#include <fnmatch.h>
#include <stdio.h>
#include <string.h>

/* Leave something behind on the stack. */
static void __attribute__ ((noinline))
fill (int c)
{
  volatile int a[2000];
  for (int i = 0; i < 2000; i++)
    a[i] = c;
}

int
main (void)
{
  static const char *const t[][2] = { { "foo\\", "foo" }, { "\\", "" }, { "*\\", "foo" }, { "[a]\\", "a" }, { "[a\\", "[a" } };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < sizeof t / sizeof *t; i++)
    {
      fill (0);
      int r0 = fnmatch (t[i][0], t[i][1], 0);
      fill ('*');
      int r1 = fnmatch (t[i][0], t[i][1], 0);
      fill ('x');
      int r2 = fnmatch (t[i][0], t[i][1], 0);
      printf ("%s: fnmatch (\"%s\", \"%s\", 0) = %d, or %d or %d with other garbage on the stack; expected 1\n",
	      r0 && r1 && r2 ? "ok" : "BUG", t[i][0], t[i][1], r0, r1, r2);
    }
}
