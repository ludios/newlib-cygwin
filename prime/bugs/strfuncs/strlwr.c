/* strlwr() and strupr() */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <unistd.h>
#include <sys/wait.h>
static void hex (const char *s) { for (; *s; s++) printf (*s > 32 && *s < 127 && *s != '\\' ? "%c" : "\\x%02x", (unsigned char) *s); }
static int bad;
static void t (const char *loc, int up, const char *in, const char *want)
{
  char b[100]; strcpy (b, in); setlocale (LC_ALL, loc); up ? strupr (b) : strlwr (b);
  int ok = !strcmp (b, want); bad |= !ok;
  printf ("%s: %s: %s (\"", ok ? "ok" : "BUG", loc, up ? "strupr" : "strlwr"); hex (in); printf ("\") = "); hex (b); printf (", expected "); hex (want); puts ("");
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int n = 32766; n < 32770; n++)
    {
      char *b = malloc (n + 1); memset (b, 'A', n); b[n] = 0; strlwr (b);
      int l = strspn (b, "a"); bad |= l != n;
      printf ("%s: strlwr() of %d letters changed %d of them, expected all\n", l == n ? "ok" : "BUG", n, l);
      free (b);
    }
  pid_t p = fork ();
  if (!p) { char *b = malloc (2000001); memset (b, 'A', 2000000); b[2000000] = 0; strlwr (b); _exit (0); }
  int s; waitpid (p, &s, 0); bad |= s != 0;
  printf ("%s: strlwr() of 2000000 letters: status %#x, expected 0\n", s ? "BUG" : "ok", s);
  t ("C.UTF-8", 0, "\xc3\x84" "B", "\xc3\xa4" "b");
  t ("C.UTF-8", 0, "*\xef\x80\xaa*", "*\xef\x80\xaa*");
  t ("en_US.ISO-8859-1", 1, "\xff" "abc", "\xff" "ABC");
  t ("C", 0, "\xff" "ABC", "\xff" "abc");
  return bad;
}
