/* open() of a directory with O_RDWR must fail with EISDIR. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
int main(int argc,char**argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char*p=argc>1?argv[1]:"//localhost";
  errno=0; int fd=open(p,O_RDWR),e=errno;
  printf("%s: open(\"%s\", O_RDWR) = %d (%s), expected -1 (Is a directory)\n",fd<0&&e==EISDIR?"ok":"BUG",p,fd,strerror(e));
  return fd>=0;
}
