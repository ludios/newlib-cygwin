/* /proc/self/exe of /tmp/foo.exe must lead to that file, even if there is also
   a file /tmp/foo, as with the wrapper scripts of libtool. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

int
main (int argc, char **argv)
{
  char p[1000], buf[10] = "";
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("/tmp", 01777);
  if (argc == 1)
    {
      snprintf (p, sizeof p, "rm -f /tmp/foo.exe /tmp/foo; echo '#!/bin/sh' > /tmp/foo; if [ -e %s.exe ]; then cat %s.exe; else cat %s; fi > /tmp/foo.exe; chmod +x /tmp/foo.exe /tmp/foo; /tmp/foo.exe x", argv[0], argv[0], argv[0]);
      return system (p);
    }
  struct stat a, b;
  int n = readlink ("/proc/self/exe", p, sizeof p - 1);
  p[n] = 0;
  read (open ("/proc/self/exe", O_RDONLY), buf, 9);
  stat ("/proc/self/exe", &a);
  stat ("/tmp/foo.exe", &b);
  if (a.st_ino != b.st_ino)
    printf ("BUG: /proc/self/exe -> %s, a file that begins with '%.9s', expected /tmp/foo.exe\n", p, buf);
  else
    printf ("ok: /proc/self/exe -> %s\n", p);
}
