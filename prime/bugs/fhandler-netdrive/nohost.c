/* open() of a computer that doesn't exist must fail with ENOENT, as stat() does. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
int main(void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct stat st; const char*p="//no-such-host";
  int r=stat(p,&st),e=errno; errno=0; int fd=open(p,O_RDONLY),e2=errno;
  printf("%s: stat(\"%s\") = %d (%s), open() = %d (%s), expected -1 (No such file or directory)\n",fd>=0?"BUG":"ok",p,r,strerror(e),fd,strerror(e2));
  return fd>=0;
}
