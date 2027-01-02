/* In a charset other than UTF-8, Ctrl-X and a 4 byte UTF-8 sequence, just where
   only one element of the buffer is left, make _sys_mbstowcs() write beyond its
   end, here beyond a buffer of 257 elements on the stack. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <pwd.h>
#include <unistd.h>
#include <sys/wait.h>
int main (void)
{
  int bad = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "en_US.ISO-8859-1");
  for (int n = 255; n < 258; n++)
    {
      pid_t p = fork ();
      if (!p)
	{
	  static char name[20000]; memset (name, 'A', sizeof name - 1);
	  memcpy (name + n, "\x18\xF0\x9F\x98\x80", 5);
	  _exit (getpwnam (name) != NULL);
	}
      int st; waitpid (p, &st, 0); bad |= st != 0;
      printf ("%s: getpwnam() of a long name with \\x18\\xf0\\x9f\\x98\\x80 at %d: status %#x, expected 0\n", st ? "BUG" : "ok", n, st);
    }
  return bad;
}
