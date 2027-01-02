/* got_usr_bin stays true after a process has set up the first mount table. So
   the table that it sets up after seteuid() lacks /usr/bin and /usr/lib.
   Must run as SYSTEM, see usrbin.sh. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <mntent.h>
#include <stdlib.h>
#include <sys/stat.h>
static int list (const char *what)
{
  struct mntent *m;
  int r = 0;
  FILE *f = setmntent (MOUNTED, "r");
  printf ("%s, euid %d:", what, (int) geteuid ());
  while ((m = getmntent (f)))
    {
      printf (" %s", m->mnt_dir);
      r |= !strcmp (m->mnt_dir, "/usr/bin");
    }
  printf ("\n");
  endmntent (f);
  return r;
}
int main (int argc, char **argv)
{
  struct stat st;
  freopen ("/usrbin.out", "w", stdout);
  setvbuf (stdout, NULL, _IONBF, 0);
  list ("start");
  errno = 0;
  int r = seteuid (atoi (argv[1]));
  printf ("seteuid = %d %s\n", r, strerror (errno));
  int ok = list ("after seteuid");
  printf ("%s /usr/bin is %smounted, stat (/usr/bin/ls.exe) = %d, expected 0\n",
          ok ? "ok" : "BUG", ok ? "" : "not ", stat ("/usr/bin/ls.exe", &st));
  return 0;
}
