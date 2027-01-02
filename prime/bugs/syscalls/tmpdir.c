/* tmpfile() fails if TMPDIR names a directory that doesn't exist. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setenv ("TMPDIR", "/nonexistent", 1);
  FILE *f = tmpfile ();
  printf ("%s: tmpfile() with TMPDIR=/nonexistent: %s, expected success, as /tmp exists\n", f ? "ok" : "BUG", f ? "success" : strerror (errno));
  return 0;
}
