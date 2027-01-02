/* fnmatch() with bytes that aren't valid UTF-8: mbsnrtowci() in strfuncs.cc
   steps backwards in the string, also to before its beginning. */
#include <errno.h>
#include <fnmatch.h>
#include <locale.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static void
show (const char *s)
{
  for (; *s; s++)
    printf (*s < 0 ? "\\x%02x" : "%c", (unsigned char) *s);
}

static void
t (const char *p, const char *s, int want)
{
  int got = fnmatch (p, s, 0);
  printf ("%s: fnmatch (\"", got == want ? "ok" : "BUG");
  show (p);
  printf ("\", \"");
  show (s);
  printf ("\", 0) = %d, expected %d\n", got, want);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "C.UTF-8");
  t ("*.txt", "b\xe4r.txt", 0);
  t ("b?r.txt", "b\xe4r.txt", 0);
  t ("*", "b\xe4r.txt", 0);
  t ("b\xe4r.txt", "b\xe4r.txt", 0);
  t ("bcdefghi\xe4xyz", "bcdefghi\xf6uvw", 1);
  t ("/home/j\xf6rg", "/home/j\xe4rn", 1);
  t ("b\xe4", "b\xf6", 1);

  /* A string at the beginning of a page, after one that isn't accessible */
  size_t size = 65536;
  char *m = mmap (NULL, 2 * size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  mprotect (m, size, PROT_NONE);
  strcpy (m + size, "\xe4r");
  pid_t pid = fork ();
  if (!pid)
    _exit (fnmatch ("?r", m + size, 0));
  int status;
  waitpid (pid, &status, 0);
  if (WIFSIGNALED (status))
    printf ("BUG: fnmatch (\"?r\", \"\\xe4r\", 0) was killed by signal %d, as it read before the string; expected 0\n", WTERMSIG (status));
  else
    printf ("%s: fnmatch (\"?r\", \"\\xe4r\", 0) = %d, expected 0\n", status ? "BUG" : "ok", WEXITSTATUS (status));
}
