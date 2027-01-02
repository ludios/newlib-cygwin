/* read() from a directory must fail with EISDIR. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
int main(int argc,char**argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char*p=argc>1?argv[1]:"//localhost"; char b[10];
  int fd=open(p,O_RDONLY); if(fd<0){perror(p);return 2;}
  errno=0; int n=read(fd,b,sizeof b),e=errno;
  printf("%s: read() from %s = %d (%s), expected -1 (Is a directory)\n",n<0&&e==EISDIR?"ok":"BUG",p,n,strerror(e));
  return n>=0;
}
