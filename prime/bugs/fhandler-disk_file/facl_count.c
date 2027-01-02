/* facl (GETACLCNT) and facl (GETACL) */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <cygwin/acl.h>
int
main (void)
{
  aclent_t acl[1000];
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("acl", O_CREAT | O_RDWR, 0600);
  int count = facl (fd, GETACLCNT, 0, NULL);
  int all = facl (fd, GETACL, 1000, acl);
  unlink ("acl");
  printf ("%s: facl (GETACLCNT) = %d, but facl (GETACL) returns %d entries; expected the same\n",
	  count == all ? "ok" : "BUG", count, all);
  return 0;
}
