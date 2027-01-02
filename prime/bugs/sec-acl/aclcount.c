/* acl(GETACLCNT) has to return the number of entries that acl(GETACL) returns,
   and acl_extended_file() 1 if there are more than 3. */
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <cygwin/acl.h>
#include <acl/libacl.h>

int main ()
{
  aclent_t a[100];
  int n;

  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("aclcount.f");
  close (open ("aclcount.f", O_CREAT | O_RDWR, 0644));
  aclent_t *e = aclfromtext ("user::rw-,group::r--,group:545:rw-,mask::rw-,other::r--", &n);
  if (acl ("aclcount.f", SETACL, n, e))
    perror ("SETACL");
  int cnt = acl ("aclcount.f", GETACLCNT, 0, NULL);
  n = acl ("aclcount.f", GETACL, 100, a);
  printf ("%s: GETACLCNT returns %d (expected: %d, as GETACL does)\n", cnt == n ? "ok" : "BUG", cnt, n);
  int x = acl_extended_file ("aclcount.f");
  printf ("%s: acl_extended_file() returns %d (expected: 1)\n", x == 1 ? "ok" : "BUG", x);
  unlink ("aclcount.f");
  return 0;
}
