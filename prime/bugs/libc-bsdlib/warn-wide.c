/* warn() after the program has written wide characters to stderr: Linux
   prints the message, as always.  */
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>

int
main (void)
{
  char buf[256];
  int p[2], n;
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "C.UTF-8");
  pipe2 (p, O_NONBLOCK);
  dup2 (p[1], 2);
  fwprintf (stderr, L"wide\n");
  n = read (p[0], buf, sizeof buf - 1);
  errno = ENOENT;
  warn ("foo");
  n = read (p[0], buf, sizeof buf - 1);
  buf[n < 0 ? 0 : n] = 0;
  printf ("%s warn (\"foo\") after fwprintf (stderr): printed \"%s\"; expected \"warn-wide: foo: No such file or directory\\n\"\n",
	  strstr (buf, ": foo: No such") ? "ok" : "BUG", buf);
  errno = ENOENT;
  perror ("foo");
  n = read (p[0], buf, sizeof buf - 1);
  buf[n < 0 ? 0 : n] = 0;
  printf ("   perror (\"foo\"): printed \"%s\"\n", buf);
  fprintf (stderr, "foo");
  n = read (p[0], buf, sizeof buf - 1);
  buf[n < 0 ? 0 : n] = 0;
  printf ("   fprintf (\"foo\"): printed \"%s\"\n", buf);
  return 0;
}
