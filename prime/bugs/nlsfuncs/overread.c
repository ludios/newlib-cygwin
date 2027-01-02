/* strcoll() and strxfrm() read on after the end of a string that ends in the
   middle of a character. */
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "en_US.UTF-8");
  /* Three of the four bytes of an emoji, and different bytes after the NUL. */
  static const char a[] = "x\xf0\x9f\x98\0aaa", b[] = "x\xf0\x9f\x98\0zzz";
  int r = strcoll (a, b);

  char *p = mmap (0, 2 * 65536, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
  mprotect (p + 65536, 65536, PROT_NONE);
  char *s = p + 65536 - 5;
  strcpy (s, "x\xf0\x9f\x98");
  if (!fork ())
    {
      strcoll (s, "x");
      _exit (0);
    }
  int st;
  wait (&st);
  printf ("%s strcoll() of two equal strings: %d, expected 0; at the end of a page: %s, expected no signal\n",
	  r || st ? "BUG" : "ok", r, WIFSIGNALED (st) ? strsignal (WTERMSIG (st)) : "no signal");
}
