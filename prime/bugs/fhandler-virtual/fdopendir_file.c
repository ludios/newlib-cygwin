/* fdopendir() on a file must fail with ENOTDIR.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char *const files[] = { "/proc/version", "/proc/self/stat", "/proc/self/exe", argv[0] };
  for (int i = 0; i < 4; i++)
    {
      int fd = open (files[i], O_RDONLY);
      errno = 0;
      DIR *d = fdopendir (fd);
      int e = errno, n = 0;
      struct dirent *de;
      char first[1000] = "";
      while (d && (de = readdir (d)))
	if (++n <= 4)
	  strcat (strcat (first, " "), de->d_name);
      if (d)
	printf ("BUG: fdopendir (%s) worked, and readdir() returned %d entries:%s ..., expected ENOTDIR\n", files[i], n, first);
      else
	printf ("%s: fdopendir (%s) failed with %s\n", e == ENOTDIR ? "ok" : "BUG", files[i], strerror (e));
    }
  return 0;
}
