/* readdir() shows mount points in a directory of a different case. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <dirent.h>
#include <sys/mount.h>
#include <sys/cygwin.h>
#include <sys/stat.h>
int main (void)
{
  struct stat st;
  char bin[300];
  setvbuf (stdout, NULL, _IONBF, 0);
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/bin", bin, sizeof bin);
  printf ("mount (/TEST/mnt) = %d\n", mount (bin, "/TEST/mnt", 0));
  DIR *d = opendir ("/test");
  struct dirent *e;
  int found = 0;
  while ((e = readdir (d)))
    found |= !strcmp (e->d_name, "mnt");
  closedir (d);
  int r = stat ("/test/mnt", &st);
  printf ("%s readdir (/test) %s \"mnt\", stat (/test/mnt) = %d (%s)\n", found && r ? "BUG" : "ok",
          found ? "returns" : "doesn't return", r, strerror (errno));
  return 0;
}
