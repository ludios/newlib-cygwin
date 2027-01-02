/* d_ino of an entry must be the st_ino that stat() tells. */
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
int main(int argc,char**argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char*p=argc>1?argv[1]:"//"; int bad=0,n=0;
  DIR*d=opendir(p); struct dirent*e; if(!d){perror(p);return 2;}
  while((e=readdir(d))){
    char f[1000]; struct stat st; snprintf(f,1000,"%s%s%s",p,p[strlen(p)-1]=='/'?"":"/",e->d_name);
    if(lstat(f,&st)) { perror(f); continue; }
    n++;
    if(st.st_ino!=e->d_ino){ bad++; if(bad<4)printf("BUG: %s: d_ino %lx, expected the st_ino %lx\n",f,(long)e->d_ino,(long)st.st_ino); }
  }
  if(!bad)printf("ok: %s, %d entries\n",p,n);
  return bad!=0;
}
