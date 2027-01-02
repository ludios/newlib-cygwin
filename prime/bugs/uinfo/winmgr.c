/* The gid of two well-known groups can't be looked up. */
#include <stdio.h>
#include <unistd.h>
#include <grp.h>
#include <windows.h>
#include <sddl.h>
#include <sys/cygwin.h>
#include <sys/wait.h>
int main (void)
{
  const char *sids[] = { "S-1-5-65-1", "S-1-5-90-0", "S-1-5-64-10" };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 3; i++)
    {
      int fd[2];
      unsigned gid = -1;
      pipe (fd);
      if (!fork ())	/* so that the parent hasn't cached the group */
	{
	  PSID sid;
	  ConvertStringSidToSidA (sids[i], &sid);
	  gid = cygwin_internal (CW_GET_GID_FROM_SID, sid);
	  write (fd[1], &gid, 4);
	  _exit (0);
	}
      read (fd[0], &gid, 4);
      wait (NULL);
      struct group *gr = getgrgid (gid);
      if (!gr)
	printf ("BUG %s has the gid %u, but getgrgid (%u) returned NULL, expected a group\n", sids[i], gid, gid);
      else
	printf ("ok %s: getgrgid (%u) returned \"%s\"\n", sids[i], gid, gr->gr_name);
    }
  return 0;
}
