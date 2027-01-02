/* acl() on virtual files: GETACL must agree with stat(), and SETACL must not claim to
   have changed anything. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <cygwin/acl.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *const names[] = { "/proc/version", "/proc/registry/HKEY_LOCAL_MACHINE/SECURITY", "/proc/registry/HKEY_CURRENT_USER/Software", "/proc/sys/Device/Null" };
  for (int i = 0; i < 4; i++)
    {
      struct stat s;
      aclent_t a[10];
      if (stat (names[i], &s) || acl (names[i], GETACL, 10, a) < 3)
	{
	  perror (names[i]);
	  continue;
	}
      int m = a[0].a_perm << 6 | a[1].a_perm << 3 | a[2].a_perm;
      printf ("%s: %s: mode %03o, owner %u with stat(), mode %03o, owner %u with acl()\n", m == (s.st_mode & 0777) && a[0].a_id == s.st_uid ? "ok" : "BUG",
	      names[i], s.st_mode & 0777, s.st_uid, m, a[0].a_id);
      a[2].a_perm = 7;
      errno = 0;
      int r = acl (names[i], SETACL, 3, a), e = errno;
      printf ("%s: %s: acl (SETACL) returned %d (%s), expected -1\n", r ? "ok" : "BUG", names[i], r, strerror (e));
    }
  return 0;
}
