/* Nobody may do anything with a file whose DACL has no entries, but acl() says
   that everybody may do everything, and chown() makes this true.
   Run it with ADMIN=1, because chown() needs to open the file. */
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cygwin/acl.h>
#include <windows.h>
#include <aclapi.h>

int main ()
{
  struct stat st;
  aclent_t a[100];
  ACL empty;

  setvbuf (stdout, NULL, _IONBF, 0);
  close (open ("emptydacl.f", O_CREAT | O_RDWR, 0600));
  InitializeAcl (&empty, sizeof empty, ACL_REVISION);
  SetNamedSecurityInfoA ("emptydacl.f", SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, NULL, NULL, &empty, NULL);
  acl ("emptydacl.f", GETACL, 100, a);
  printf ("%s: acl() says %o%o%o (expected: 000)\n", a[0].a_perm || a[1].a_perm || a[2].a_perm ? "BUG" : "ok", a[0].a_perm, a[1].a_perm, a[2].a_perm);
  int r = chown ("emptydacl.f", -1, 545);
  stat ("emptydacl.f", &st);
  printf ("%s: after chown(), which returned %d, the mode is %04o (expected: 0000)\n", st.st_mode & 0777 ? "BUG" : "ok", r, st.st_mode & 07777);
  unlink ("emptydacl.f");
  return 0;
}
