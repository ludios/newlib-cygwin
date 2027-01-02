/* listxattr() of a name of 256 to 259 bytes reports a length that is 256 too
   small, and writes up to 256 bytes behind the end of the buffer. */
#include "xa.h"
int main (void)
{
  start ();
  char name[261]; memset (name, 'n', sizeof name); memcpy (name, "user.", 5); name[256] = 0;
  if (setxattr ("f", name, "x", 1, 0)) { printf ("ok: setxattr refuses a name of 256 bytes: %s\n", strerror (errno)); return 0; }
  long need = listxattr ("f", NULL, 0);
  char *buf = malloc (1000); memset (buf, 0x55, 1000);
  long got = listxattr ("f", buf, need);		/* a buffer of the size that it asked for */
  int over = 0;
  for (int i = need; i < 1000; i++) over += buf[i] != 0x55;
  if (need != 257 || over)
    printf ("BUG: listxattr() needs %ld bytes, expected 257; with a buffer of that size it returned %ld and changed %d bytes behind it, expected 0\n", need, got, over);
  else
    puts ("ok");
}
