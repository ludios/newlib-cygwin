/* mount() with MOUNT_BIND doesn't normalize the source, so "/usr/lib/../share"
   becomes C:\cygwin64\share instead of C:\cygwin64\usr\share. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <mntent.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/cygwin.h>
static void try (const char *src)
{
  struct mntent *m;
  struct stat a, b;
  char win[1000] = "", mounted[1000] = "", *p;
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, src, win, sizeof win);
  while ((p = strchr (win, '\\'))) *p = '/';
  errno = 0;
  int r = mount (src, "/bound", MOUNT_BIND);
  FILE *f = setmntent (MOUNTED, "r");
  while ((m = getmntent (f)))
    if (!strcmp (m->mnt_dir, "/bound"))
      strcpy (mounted, m->mnt_fsname);
  endmntent (f);
  printf ("%s mount (%s, /bound, MOUNT_BIND) = %d: mounted %s, expected %s\n",
          !strcmp (mounted, win) ? "ok" : "BUG", src, r, mounted, win);
  umount ("/bound");
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try ("/usr/share");
  try ("/usr/lib/../share");
  try ("/usr//bin");
  return 0;
}
