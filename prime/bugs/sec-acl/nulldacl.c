/* Everybody may do everything with a file that has no DACL, but stat() says
   that its mode is 0. */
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

  setvbuf (stdout, NULL, _IONBF, 0);
  close (open ("nulldacl.f", O_CREAT | O_RDWR, 0644));
  SetNamedSecurityInfoA ("nulldacl.f", SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, NULL, NULL, NULL, NULL);
  stat ("nulldacl.f", &st);
  acl ("nulldacl.f", GETACL, 100, a);
  printf ("%s: stat() says mode %04o, and acl() %o%o%o (expected: 0777, 777)\n", (st.st_mode & 0777) == 0777 ? "ok" : "BUG",
	  st.st_mode & 07777, a[0].a_perm, a[1].a_perm, a[2].a_perm);
  unlink ("nulldacl.f");
  return 0;
}
