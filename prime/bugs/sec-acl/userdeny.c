/* An ACL entry for a user has to decide alone about what this user may do. But
   if he lacks a permission there, he still gets it from the entry of a group
   that he is a member of, because there is no ACE that denies it. Run it with
   ADMIN=1, because the file must belong to somebody else. It tests the execute
   permission, which an administrator's privileges don't override. */
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <cygwin/acl.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char *f = "userdeny.f";
  unlink (f);
  close (open (f, O_CREAT | O_RDWR, 0644));
  /* Owner: Administrators, group: Users. I am in Users. */
  if (chown (f, 544, 545))
    printf ("chown: errno %d\n", errno);
  aclent_t a[] = { { USER_OBJ, -1, 7 }, { USER, getuid (), 0 }, { GROUP_OBJ, -1, 5 }, { CLASS_OBJ, -1, 5 }, { OTHER_OBJ, -1, 0 } };
  if (acl (f, SETACL, 5, a))
    printf ("SETACL: errno %d\n", errno);
  aclent_t b[100];
  int n = acl (f, GETACL, 100, b);
  printf ("ACL:");
  for (int i = 0; i < n; ++i)
    printf (" %x:%d:%o", b[i].a_type, (int) b[i].a_id, b[i].a_perm);
  errno = 0;
  int r = access (f, X_OK);
  printf ("\n%s: user %d has the entry user:%d:---, and access(X_OK) returns %d, errno %d (expected: -1, errno %d)\n",
	  r ? "ok" : "BUG", getuid (), getuid (), r, errno, EACCES);
  unlink (f);
  return 0;
}
