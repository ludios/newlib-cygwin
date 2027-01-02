/* readlink() of symbolic links in the NT namespace whose target doesn't begin
   with a backslash.  */
#include "nt.h"

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char buf[1000], path[] = "/proc/sys/KnownDlls/KnownDllPath";
  ssize_t n = readlink (path, buf, sizeof buf - 1);
  buf[n < 0 ? 0 : n] = 0;
  printf ("%s: readlink (\"%s\") returns \"%s\", expected e.g. \"/proc/sys/GLOBAL??/C:/WINDOWS/System32\"\n",
	  strncmp (buf, "/proc/sysC:", 11) ? "ok" : "BUG", path, buf);
  struct stat st;
  int r = stat (path, &st);
  printf ("%s: stat() on it returns %d (%s), expected 0\n", r ? "BUG" : "ok", r, r ? strerror (errno) : "-");
}
