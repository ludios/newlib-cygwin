/* A back reference to a group that didn't take part in the match: regexec()
   goes on behind the end of the string.  */
#include "h.h"
/* S is followed by AFTER, or if that is NULL, by memory that can't be read.  */
static void inside (const char *re, const char *s, const char *after)
{
  int *m = mmap (NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  char *p = mmap (NULL, 0x20000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0), *buf = p;
  mprotect (p + 0x10000, 0x10000, PROT_NONE);
  if (after) strcpy (buf + strlen (s) + 1, after); else buf = p + 0x10000 - strlen (s) - 1;
  strcpy (buf, s);
  pid_t pid = fork ();
  if (pid == 0)
    {
      regex_t r; regmatch_t g[1];
      regcomp (&r, re, E);
      m[0] = regexec (&r, buf, 1, g, 0); m[1] = g[0].rm_so; m[2] = g[0].rm_eo;
      _exit (0);
    }
  const char *what = wait_for (pid);
  printf ("%s /%s/ on \"%s\" (%d bytes): ", what || m[0] == 0 && m[2] > strlen (s) ? "BUG" : "ok ", re, s, (int) strlen (s));
  if (what) printf ("%s", what); else if (m[0]) printf ("no match"); else printf ("match %d-%d", m[1], m[2]);
  printf (", expected no match behind the end\n");
}
int main (void)
{
  START;
  inside ("((a*)b)*\\2", "c", "xxab");
  inside ("((a*)b)*\\2", "c", NULL);
  inside ("(([a-z]*),)*\\2$", "foo", "bar,baz,");
  inside ("(([a-z]*),)*\\2$", "foo", NULL);
}
