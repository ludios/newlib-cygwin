/* /proc/registry: access() says that values are executable, and stat() says
   that users who may open a key may not search it. */
#include <stdio.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

int main (void)
{
  struct stat st;
  const char *v = "/proc/registry/HKEY_LOCAL_MACHINE/SOFTWARE/Microsoft/Windows NT/CurrentVersion/ProductName";
  const char *k = "/proc/registry/HKEY_LOCAL_MACHINE";

  setvbuf (stdout, NULL, _IONBF, 0);
  stat (v, &st);
  int r = access (v, X_OK);
  printf ("%s: a value has mode %o, access (, X_OK) returned %d, expected -1\n", !r && !(st.st_mode & 0111) ? "BUG" : "ok", st.st_mode, r);
  stat (k, &st);
  DIR *d = opendir (k);
  printf ("%s: HKEY_LOCAL_MACHINE has mode %o, expected 40555, opendir() %s\n", d && !(st.st_mode & 1) && (st.st_mode & 4) ? "BUG" : "ok", st.st_mode, d ? "works" : "fails");
  return 0;
}
