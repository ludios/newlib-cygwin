/* After a Windows program has added an entry to the ACL of a setuid, setgid or
   sticky file, or one with a mode such as 0475, acl_get_file() returns an
   ACL without a mask, which is invalid.  */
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
  static const int mode[] = { 0755, 04755, 0475 };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 3; ++i)
    {
      unlink ("nomask.f");
      close (open ("nomask.f", O_CREAT | O_RDWR, 0644));
      acl_set_file ("nomask.f", ACL_TYPE_ACCESS, acl_from_mode (0644));
      chmod ("nomask.f", mode[i]);
      system ("/cygdrive/c/Windows/System32/icacls.exe nomask.f /grant '*S-1-5-32-545:(W)' >/dev/null");
      acl_t a = acl_get_file ("nomask.f", ACL_TYPE_ACCESS);
      if (!a)
	{
	  perror ("acl_get_file");
	  return 1;
	}
      int valid = !acl_valid (a), last;
      errno = 0;
      char *t = acl_to_any_text (a, NULL, ',', TEXT_ABBREVIATE | TEXT_NUMERIC_IDS);
      printf ("%s: mode %04o: acl_get_file() gives an ACL of %d entries, %s (%s), text: %s, expected a valid one\n",
	      valid ? "ok" : "BUG", mode[i], acl_entries (a), valid ? "valid" : "invalid", acl_error (acl_check (a, &last)) ?: "", t ? t : strerror (errno));
    }
  unlink ("nomask.f");
  return 0;
}
