/* eucJP: reads behind the end of a string that ends with 0x8f, and takes ASCII
   characters for the second or third byte of a character */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <locale.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
static int bad;
static void t (const char *what, long got, long want) { bad |= got != want; printf ("%s: %s = %ld, expected %ld\n", got == want ? "ok" : "BUG", what, got, want); }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (!setlocale (LC_ALL, "ja_JP.eucJP")) { puts ("no locale"); return 2; }
  mbstate_t st; wchar_t w[10];
  memset (&st, 0, sizeof st); t ("mbrtowc (&w, \"\\xb0/\", 2, &st)", mbrtowc (w, "\xb0/", 2, &st), -1);
  memset (&st, 0, sizeof st); t ("mbrtowc (&w, \"\\x8f\\xb0/\", 3, &st)", mbrtowc (w, "\x8f\xb0/", 3, &st), -1);
  t ("mbstowcs (w, \"\\xb0<b>\", 10)", mbstowcs (w, "\xb0<b>", 10), -1);
  long ps = sysconf (_SC_PAGESIZE);
  char *m = mmap (NULL, 2 * ps, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  mprotect (m + ps, ps, PROT_NONE);
  strcpy (m + ps - 3, "a\x8f");
  pid_t p = fork ();
  if (!p) { mbstowcs (w, m + ps - 3, 10); _exit (0); }
  int s; waitpid (p, &s, 0); t ("status after mbstowcs (w, \"a\\x8f\", 10) at the end of a mapping", s, 0);
  return bad;
}
