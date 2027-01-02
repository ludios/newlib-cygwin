/* A group without a SID in /etc/group gets the SID of another group, whose
   place in the cache it takes after the file has changed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <grp.h>
#include <windows.h>
#include <sddl.h>
#include <sys/cygwin.h>
static void put (const char *s)
{
  FILE *f = fopen ("/etc/group", "w");
  fputs (s, f);
  fclose (f);
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      if (!access ("/etc/group", F_OK)) { puts ("/etc/group exists"); return 1; }
      put ("guests:S-1-5-32-546:7000:\n");
      system ("/cygdrive/c/Windows/System32/cmd.exe /c stalesid.exe 2");
      unlink ("/etc/group");
      return 0;
    }
  PSID sid;
  ConvertStringSidToSidA ("S-1-5-32-546", &sid);
  getgrnam ("guests");
  sleep (1);
  put ("posix::5000:\nguests:S-1-5-32-546:7000:\n");
  getgrnam ("posix");
  int gid = cygwin_internal (CW_GET_GID_FROM_SID, sid);
  if (gid != 7000)
    printf ("BUG files of the group \"guests\", S-1-5-32-546, have the gid %d of the group \"posix\", expected 7000\n", gid);
  else
    printf ("ok gid %d\n", gid);
  return 0;
}
