/* Needs the NFS client of Windows, and a server with a dot in its name that has only
   hidden shares ("//127.0.0.1"), or for which Windows chooses the NFS provider. */
#include <stdio.h>
#include <dirent.h>
#include <errno.h>
#include <string.h>
int main(int argc,char**argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for(int i=1;i<argc;i++){
    errno=0; DIR*d=opendir(argv[i]);
    printf("%s: opendir(\"%s\") = %p, errno %d (%s), expected an empty directory\n",d?"ok":"BUG",argv[i],d,errno,strerror(errno));
  }
}
