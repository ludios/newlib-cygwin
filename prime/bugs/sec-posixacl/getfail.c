/* If the permissions of a directory can't be read, acl_get_fd() must return
   NULL with EACCES.  But it returns what was in its buffer before, such as the
   ACL of another file.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/acl.h>
#include <acl/libacl.h>
#include <cygwin/acl.h>

#define ICACLS "/cygdrive/c/Windows/System32/icacls.exe "

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("getfail.good", 0755);
  acl_t a = acl_from_text ("u::rwx,g::---,g:545:rwx,m::rwx,o::---");
  if (acl_set_file ("getfail.good", ACL_TYPE_ACCESS, a) || acl_set_file ("getfail.good", ACL_TYPE_DEFAULT, a))
    perror ("acl_set_file");
  mkdir ("getfail.d", 0700);
  /* The owner may list the directory and change its permissions, but not read them.  */
  system (ICACLS "getfail.d /reset >/dev/null; "
	  ICACLS "getfail.d /inheritance:r /grant:r '*S-1-3-4:(RD,RA,X,S,WDAC,DE)' >/dev/null");
  DIR *d = opendir ("getfail.d");
  if (!d) { perror ("opendir"); return 1; }
  static aclent_t b[MAX_ACL_ENTRIES];
  errno = 0;
  int n = facl (dirfd (d), GETACL, MAX_ACL_ENTRIES, b);
  printf ("facl (GETACL) of getfail.d: %d %s\n", n, strerror (errno));
  for (int type = 0; type < 2; ++type)
    {
      acl_free (acl_get_file ("getfail.good", ACL_TYPE_ACCESS));
      errno = 0;
      a = acl_get_fd_np (dirfd (d), type ? ACL_TYPE_DEFAULT : ACL_TYPE_ACCESS);
      if (a)
	{
	  char *t = acl_to_any_text (a, NULL, ',', TEXT_ABBREVIATE | TEXT_NUMERIC_IDS);
	  printf ("BUG: acl_get_fd_np (%s): an ACL of %d entries, %s, expected NULL, Permission denied\n", type ? "default" : "access", acl_entries (a), t ? t : "");
	}
      else
	printf ("%s: acl_get_fd_np (%s): NULL, %s, expected NULL, Permission denied\n", errno == EACCES ? "ok" : "BUG", type ? "default" : "access", strerror (errno));
    }
  closedir (d);
  if (rmdir ("getfail.d") || rmdir ("getfail.good"))
    perror ("rmdir");
  return 0;
}
