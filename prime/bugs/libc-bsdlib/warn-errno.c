/* warn() reads errno only after it has printed the message, which can change
   it.  */
#include <err.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int
main (void)
{
  char buf[256];
  int p[2], n;
  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  dup2 (p[1], 2);
  errno = ENOENT;
  /* This character doesn't exist in the locale "C".  */
  warn ("%ls", L"\x20ac");
  n = read (p[0], buf, sizeof buf - 1);
  buf[n < 0 ? 0 : n] = 0;
  buf[strcspn (buf, "\n")] = 0;
  printf ("%s warn (\"%%ls\") with errno ENOENT: \"%s\"; expected \"...: %s\"\n",
	  strstr (buf, strerror (ENOENT)) ? "ok" : "BUG", buf,
	  strerror (ENOENT));
  return 0;
}
