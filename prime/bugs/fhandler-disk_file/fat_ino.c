/* d_ino and st_ino on a FAT32 disk */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#define DIR_ "/cygdrive/f/fhandler-disk_file"
int
main (void)
{
  struct stat st;
  struct dirent *e;
  ino_t ino = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir (DIR_, 0755);
  close (open (DIR_ "/file", O_CREAT | O_RDWR, 0644));
  lstat (DIR_ "/file", &st);
  DIR *d = opendir (DIR_);
  while ((e = readdir (d)))
    if (!strcmp (e->d_name, "file"))
      ino = e->d_ino;
  closedir (d);
  unlink (DIR_ "/file");
  rmdir (DIR_);
  printf ("%s: d_ino is %lx, and st_ino %lx; expected the same\n",
	  ino == st.st_ino ? "ok" : "BUG", (long) ino, (long) st.st_ino);
  return 0;
}
