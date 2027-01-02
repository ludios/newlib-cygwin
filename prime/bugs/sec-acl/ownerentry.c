/* If an ACL also has an entry for the owner as an additional user, e.g. since
   chown(), or for the owning group as an additional group, the mask doesn't
   limit it. So the owner can still write to the file after chmod(0444). */
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#ifdef __CYGWIN__
#include <cygwin/acl.h>
#endif
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  const char *f = "ownerentry.f";
  char text[200];
  struct stat st;

  setvbuf (stdout, NULL, _IONBF, 0);
  unlink (f);
  close (open (f, O_CREAT | O_RDWR, 0644));
  sprintf (text, "u::rwx,u:%d:rwx,g::r-x,m::rwx,o::r-x", getuid ());
  if (acl_set_file (f, ACL_TYPE_ACCESS, acl_from_text (text)))
    printf ("acl_set_file: errno %d\n", errno);
  if (chmod (f, 0444))
    printf ("chmod: errno %d\n", errno);
  stat (f, &st);
  printf ("mode %04o, ACL %s\n", st.st_mode & 07777, acl_to_any_text (acl_get_file (f, ACL_TYPE_ACCESS), NULL, ',', 0));
  errno = 0;
  int fd = open (f, O_WRONLY);
  printf ("%s: open(O_WRONLY) returned %d, errno %d (expected: -1, errno %d)\n", fd < 0 ? "ok" : "BUG", fd, errno, EACCES);
  unlink (f);
  return 0;
}
