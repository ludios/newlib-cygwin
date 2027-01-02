/* xattr.c: test the extended attributes of files */

#include "test.h"
#ifdef __CYGWIN__
#include <attr/xattr.h>
#else
#include <sys/xattr.h>
#endif

/* Make a file, and give it an attribute. */
static void
make_file (const char *attribute)
{
  int fd = open ("file", O_RDWR | O_CREAT, 0644);
  CHECK (fd >= 0 && close (fd) == 0);
  int result = setxattr ("file", attribute, "x", 1, 0);
  if (result != 0 && errno == ENOTSUP)
    {
      SKIP ("The file system of /tmp has no extended attributes.");
    }
  CHECK (result == 0);
}

FIX (long_name, 10, "listxattr() of an attribute with a very long name")
{
  /* Windows allows four more characters than Linux. */
  for (int length = 250; length < 260; length++)
    {
      char name[300] = "user.", list[1000];
      memset (name + 5, 'n', length - 5);
#ifndef __CYGWIN__
      if (length > 255)
	{
	  break;
	}
#endif
      make_file (name);
      CHECK (listxattr ("file", NULL, 0) == length + 1);
      memset (list, 'x', sizeof list);
      CHECK (listxattr ("file", list, length) == -1 && errno == ERANGE);
      CHECK (listxattr ("file", list, length + 1) == length + 1);
      CHECK (strcmp (list, name) == 0);
      for (size_t i = length + 1; i < sizeof list; i++)
	{
	  CHECK (list[i] == 'x');
	}
      CHECK (unlink ("file") == 0);
    }
}

FIX (small_buffer, 10, "listxattr() fails if the buffer is too small for all")
{
  char list[100];
  make_file ("user.one");
  make_file ("user.two");
  CHECK (listxattr ("file", NULL, 0) == 18);
  for (int size = 1; size < 18; size++)
    {
      errno = 0;
      CHECK (listxattr ("file", list, size) == -1 && errno == ERANGE);
    }
  CHECK (listxattr ("file", list, 18) == 18);
  CHECK (memcmp (list, "user.one\0user.two", 18) == 0
	 || memcmp (list, "user.two\0user.one", 18) == 0);
}
