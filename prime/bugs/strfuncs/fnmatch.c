/* fnmatch() with strings that aren't valid UTF-8, e.g. Latin-1 file names */
#include <stdio.h>
#include <fnmatch.h>
#include <locale.h>
#include <string.h>
static int bad;
static void t (const char *p, const char *s, int want)
{
  int got = fnmatch (p, s, 0); bad |= got != want;
  printf ("%s: fnmatch (\"", got == want ? "ok" : "BUG");
  for (; *p; p++) printf (*p < 0 ? "\\x%02x" : "%c", (unsigned char) *p); printf ("\", \"");
  for (; *s; s++) printf (*s < 0 ? "\\x%02x" : "%c", (unsigned char) *s);
  printf ("\", 0) = %d, expected %d\n", got, want);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "C.UTF-8");
  t ("*.txt", "resume.txt", 0);
  t ("*.txt", "r\xe9sum\xe9.txt", 0);
  t ("r\xe9sum\xe9.txt", "r\xe9sum\xe9.txt", 0);
  t ("r*", "r\xe9sum\xe9.txt", 0);
  t ("a?b", "a\xff" "b", 0);
  return bad;
}
