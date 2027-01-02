/* is_dev() is true if the strings differ. So "\??\C:\SFTP" counts as a floppy. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <mntent.h>
#include <sys/stat.h>
#include <windows.h>
static int in_mounts (const char *dir)
{
  struct mntent *m;
  int r = 0;
  FILE *f = setmntent (MOUNTED, "r");
  while ((m = getmntent (f)))
    r |= !strcmp (m->mnt_dir, dir);
  endmntent (f);
  return r;
}
static int in_cygdrive (const char *name)
{
  struct dirent *e;
  int r = 0;
  DIR *d = opendir ("/cygdrive");
  while ((e = readdir (d)))
    r |= !strcmp (e->d_name, name);
  closedir (d);
  return r;
}
int main (void)
{
  static const char *target[] = { "C:\\sftp-mount", "C:\\SFTP-mount" };
  struct stat st;
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("/cygdrive/c/sftp-mount", 0755);
  for (int i = 0; i < 2; i++)
    {
      /* These drives only exist in this logon session. */
      if (!DefineDosDeviceA (0, "Q:", target[i]))
        printf ("error %d\n", (int) GetLastError ());
      int a = in_mounts ("/cygdrive/q"), b = in_cygdrive ("q");
      printf ("%s subst Q: %s: in /etc/mtab: %d, in ls /cygdrive: %d, stat /cygdrive/q = %d, expected 1, 1, 0\n",
              a && b ? "ok" : "BUG", target[i], a, b, stat ("/cygdrive/q", &st));
      DefineDosDeviceA (DDD_REMOVE_DEFINITION, "Q:", target[i]);
    }
  rmdir ("/cygdrive/c/sftp-mount");
  return 0;
}
