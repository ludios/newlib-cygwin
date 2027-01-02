/* acl_extended_file() and acl_extended_fd() must return 1 if the ACL has more
   entries than user::, group:: and other::.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  static const char *text[] = {
    "u::rw-,g::r--,o::r--",
    "u::rw-,g::r--,g:545:rw-,m::rw-,o::r--",
    "u::rw-,g::r--,g:545:rw-,g:544:rw-,g:11:r--,m::rw-,o::---",
  };
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("extended.f");
  int fd = open ("extended.f", O_CREAT | O_RDWR, 0644);
  for (int i = 0; i < 3; ++i)
    {
      acl_t a = acl_from_text (text[i]);
      if (!a || acl_set_file ("extended.f", ACL_TYPE_ACCESS, a))
	{
	  perror ("acl_set_file");
	  return 1;
	}
      a = acl_get_file ("extended.f", ACL_TYPE_ACCESS);
      int n = acl_entries (a), want = n > 3;
      int r = acl_extended_file ("extended.f"), r2 = acl_extended_fd (fd);
      printf ("%s: ACL of %d entries (%s): acl_extended_file() %d, acl_extended_fd() %d, expected %d\n",
	      r == want && r2 == want ? "ok" : "BUG", n,
	      acl_to_any_text (a, NULL, ',', TEXT_ABBREVIATE | TEXT_NUMERIC_IDS), r, r2, want);
    }
  unlink ("extended.f");
  return 0;
}
