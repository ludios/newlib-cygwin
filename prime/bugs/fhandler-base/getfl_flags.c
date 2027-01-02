/* F_GETFL returns flags that are only for open() */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("getfl_flags.tmp", O_RDWR | O_CREAT | O_TRUNC | O_NOCTTY, 0600);
  write (fd, "data", 4);
  int flags = fcntl (fd, F_GETFL);
  int bad = flags & (O_CREAT | O_TRUNC | O_EXCL | O_NOCTTY);
  printf ("%s F_GETFL after O_RDWR|O_CREAT|O_TRUNC|O_NOCTTY has%s%s%s%s; "
	  "expected none of these\n", bad ? "BUG" : "ok",
	  bad ? "" : " none",
	  bad & O_CREAT ? " O_CREAT" : "", bad & O_TRUNC ? " O_TRUNC" : "",
	  bad & O_NOCTTY ? " O_NOCTTY" : "");
  /* A program that opens the file again in the same way */
  int again = open ("getfl_flags.tmp", flags);
  struct stat st;
  fstat (fd, &st);
  printf ("%s after opening the file again with these flags, it has %ld bytes; "
	  "expected 4\n", st.st_size == 4 ? "ok" : "BUG", (long) st.st_size);
  unlink ("getfl_flags.tmp");
  return 0;
}
