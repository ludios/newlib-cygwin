/* If an ACL has a mask, the group bits of the mode are those of the mask, says
   the manual page of Solaris. aclfrommode() then must not change GROUP_OBJ. */
#include <stdio.h>
#include <cygwin/acl.h>

int main ()
{
  aclent_t a[] = { { USER_OBJ, -1, 7 }, { USER, 1, 7 }, { GROUP_OBJ, -1, 7 }, { CLASS_OBJ, -1, 4 }, { OTHER_OBJ, -1, 0 } };
  mode_t m = 0;

  setvbuf (stdout, NULL, _IONBF, 0);
  acltomode (a, 5, &m);
  printf ("%s: group::rwx, mask::r--: acltomode() says 0%o (expected: 0740)\n", m == 0740 ? "ok" : "BUG", m);
  a[2].a_perm = 4; a[3].a_perm = 7;
  acltomode (a, 5, &m);
  printf ("%s: group::r--, mask::rwx: acltomode() says 0%o (expected: 0770)\n", m == 0770 ? "ok" : "BUG", m);
  m = 0700;
  aclfrommode (a, 5, &m);
  printf ("%s: aclfrommode(0700) made group %o, mask %o (expected: group 4, mask 0)\n", a[2].a_perm == 4 && !a[3].a_perm ? "ok" : "BUG", a[2].a_perm, a[3].a_perm);
  return 0;
}
