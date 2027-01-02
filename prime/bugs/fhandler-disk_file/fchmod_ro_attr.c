/* fchmod() of a descriptor opened with O_RDONLY doesn't remove the read-only
   attribute of a file on NTFS */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <windows.h>
int
main (void)
{
  struct stat st;
  setvbuf (stdout, NULL, _IONBF, 0);
  close (open ("roattr", O_CREAT | O_RDWR, 0644));
  SetFileAttributesA ("roattr", FILE_ATTRIBUTE_READONLY);
  int fd = open ("roattr", O_RDONLY);
  int res = fchmod (fd, 0644);
  close (fd);
  stat ("roattr", &st);
  chmod ("roattr", 0644);
  unlink ("roattr");
  printf ("%s: fchmod (fd, 0644) = %d, but stat() says 0%o; expected 0644\n",
	  (st.st_mode & 0777) == 0644 ? "ok" : "BUG", res, st.st_mode & 0777);
  return 0;
}
