/* A file that a Windows program creates in a setgid directory: its ACL has the
   "NULL SID" entry that Cygwin makes, without a mask, and an entry for a group
   that isn't the file's own one. acl() then returns an ACL without a mask, in
   the wrong order, which is invalid. chmod() doesn't work with such an ACL. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <grp.h>
#include <cygwin/acl.h>

int main ()
{
  aclent_t a[100];
  struct stat st;
  int n, c;

  setvbuf (stdout, NULL, _IONBF, 0);
  umask (022);
  unlink ("nomask.d/f"); rmdir ("nomask.d"); mkdir ("nomask.d", 0775);
  aclent_t *e = aclfromtext ("user::rwx,group::rwx,other::r-x,default:user::rwx,default:group::r-x,default:other::r-x", &n);
  acl ("nomask.d", SETACL, n, e);
  if (chown ("nomask.d", -1, 545) || chmod ("nomask.d", 02775))
    printf ("chown/chmod: errno %d\n", errno);
  system ("/cygdrive/c/Windows/System32/cmd.exe /c 'echo x > nomask.d\\f'");
  n = acl ("nomask.d/f", GETACL, 100, a);
  stat ("nomask.d/f", &st);
  printf ("mode %04o, ACL:", st.st_mode & 07777);
  for (int i = 0; i < n; ++i)
    printf (" %x:%d:%o", a[i].a_type, (int) a[i].a_id, a[i].a_perm);
  c = aclcheck (a, n, NULL);
  printf ("\n%s: aclcheck() of what acl(GETACL) returned: %d (expected: 0)\n", c ? "BUG" : "ok", c);
  n = chmod ("nomask.d/f", 0664);
  stat ("nomask.d/f", &st);
  printf ("%s: chmod(0664) returned %d, then the mode is %04o (expected: 0664)\n",
	  (st.st_mode & 0777) == 0664 ? "ok" : "BUG", n, st.st_mode & 07777);
  return 0;
}
