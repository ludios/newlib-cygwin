/* path.c: test links, shortcuts and paths that are longer or stranger than what
   programs usually make

   Anybody can have made the files in an archive or on a network drive, also so
   that they do harm to whoever looks at them. */

#include "test.h"
#include <dirent.h>
#ifdef __CYGWIN__
#include <io.h>
#include <wchar.h>
#endif

FIX (loop_before_parent, 10, "a symlink that leads to itself has no parent")
{
  struct stat st;
  CHECK (symlink ("loop", "loop") == 0);
  CHECK (stat ("loop/..", &st) == -1 && errno == ELOOP);
  CHECK (stat ("loop/../loop", &st) == -1 && errno == ELOOP);
  CHECK (stat ("nothing/..", &st) == -1 && errno == ENOENT);
  CHECK (stat ("nothing/foo/..", &st) == -1 && errno == ENOENT);
  CHECK (mknod ("file", S_IFREG | 0644, 0) == 0);
  CHECK (stat ("file/..", &st) == -1 && errno == ENOTDIR);
  CHECK (stat ("file/foo/..", &st) == -1 && errno == ENOTDIR);
}

#ifdef __CYGWIN__
/* Return the absolute path for functions of Windows. */
static wchar_t *
windows_path (const char *path)
{
  ssize_t size = cygwin_conv_path (CCP_POSIX_TO_WIN_W, path, NULL, 0);
  CHECK (size > 0);
  wchar_t *result = malloc (size);
  CHECK (result);
  CHECK (cygwin_conv_path (CCP_POSIX_TO_WIN_W, path, result, size) == 0);
  return result;
}

static void
write_file (const char *name, const void *data, ssize_t size)
{
  int fd = open (name, O_WRONLY | O_CREAT | O_EXCL | O_BINARY, 0644);
  CHECK (fd >= 0 && write (fd, data, size) == size && close (fd) == 0);
}

/* The contents of a shortcut: its header, then a list of IDs if its flag is
   set, the description, the relative path, and maybe an absolute path.  Each of
   them begins with its length in two bytes. */
static char shortcut[100000];
static size_t shortcut_size;

enum { ID_LIST = 1, DESCRIPTION = 4, RELATIVE_PATH = 8 };

static void
begin_shortcut (DWORD flags)
{
  DWORD header[19] = { 76, 0x21401, 0, 0xc0, 0x46000000,
		       flags | DESCRIPTION | RELATIVE_PATH };
  header[15] = SW_SHOWNORMAL;
  memset (shortcut, 0, sizeof shortcut);
  memcpy (shortcut, header, sizeof header);
  shortcut_size = sizeof header;
}

/* length: what it says about its length */
static void
add_to_shortcut (const void *data, size_t size, WORD length)
{
  memcpy (shortcut + shortcut_size, &length, 2);
  memcpy (shortcut + shortcut_size + 2, data, size);
  shortcut_size += 2 + size;
}

static void
expect_no_link (void *arg UNUSED)
{
  struct stat st;
  CHECK (lstat ("bad", &st) == -1 && errno == ENOENT);
  CHECK (lstat ("bad.lnk", &st) == 0);
  CHECK (S_ISREG (st.st_mode) && st.st_size == (off_t) shortcut_size);
}

/* Only those that are read-only can be links for Cygwin. */
static void
check_bad_shortcut (void)
{
  write_file ("bad.lnk", shortcut, shortcut_size);
  wchar_t *path = windows_path ("bad.lnk");
  CHECK (SetFileAttributesW (path, FILE_ATTRIBUTE_READONLY));
  bool good = succeeds (start_child (expect_no_link, NULL));
  CHECK (SetFileAttributesW (path, FILE_ATTRIBUTE_NORMAL));
  CHECK (DeleteFileW (path));
  free (path);
  CHECK (good);
}

FIX (bad_shortcut, 20, "a .lnk file with a wrong or too large length is no link")
{
  static char text[40000] = ":\\";
  memset (text + 2, 'A', sizeof text - 2);

  /* ":\" is how the description of a device begins. */
  static const int lengths[] = { 4200, 8000, sizeof text };
  for (int i = 0; i < 3; i++)
    {
      begin_shortcut (0);
      add_to_shortcut (text, lengths[i], lengths[i]);
      add_to_shortcut ("", 0, 0);
      check_bad_shortcut ();
      begin_shortcut (0);
      add_to_shortcut (text + 2, lengths[i] - 2, lengths[i] - 2);
      add_to_shortcut ("", 0, 0);
      check_bad_shortcut ();
    }

  begin_shortcut (ID_LIST);
  add_to_shortcut (text, 10, 0xffff);
  check_bad_shortcut ();

  begin_shortcut (0);
  add_to_shortcut (text, 10, 0xffff);
  check_bad_shortcut ();

  begin_shortcut (0);
  add_to_shortcut ("foo", 3, 3);
  add_to_shortcut ("foo", 3, 3);
  add_to_shortcut (L"\xfeff" L"C:\\foo", 16, 0xffff);
  check_bad_shortcut ();
}

static void
check_link (const char *name, const char *expected)
{
  char target[2 * PATH_MAX];
  ssize_t length = readlink (name, target, sizeof target - 1);
  CHECK (length >= 0);
  target[length] = 0;
  CHECK (strcmp (target, expected) == 0);
}

TEST (good_shortcut, 10, "a .lnk file can be a link or a FIFO")
{
  begin_shortcut (0);
  add_to_shortcut ("foo", 3, 3);
  add_to_shortcut ("foo", 3, 3);
  write_file ("short.lnk", shortcut, shortcut_size);
  CHECK (SetFileAttributesW (windows_path ("short.lnk"),
			     FILE_ATTRIBUTE_READONLY));
  check_link ("short", "foo");

  begin_shortcut (ID_LIST);
  add_to_shortcut ("ids", 3, 3);
  add_to_shortcut ("foo", 3, 3);
  add_to_shortcut ("foo", 3, 3);
  /* The length includes the NUL, but not the byte order mark. */
  add_to_shortcut (L"\xfeff" L"b\x00e4r", 10, 8);
  write_file ("long.lnk", shortcut, shortcut_size);
  CHECK (SetFileAttributesW (windows_path ("long.lnk"),
			     FILE_ATTRIBUTE_READONLY));
  check_link ("long", "b\u00e4r");

  struct stat st;
  CHECK (mkfifo ("fifo", 0600) == 0);
  CHECK (stat ("fifo", &st) == 0 && S_ISFIFO (st.st_mode));
  CHECK (stat ("fifo.lnk", &st) == 0 && S_ISFIFO (st.st_mode));
}

/* stat() of LINK1, which leads to LINK2/../directory, and so on.  For each "..",
   it calls itself, and its memory is only enough for about 14 of them. */
static void
follow_links (void *arg UNUSED)
{
  struct stat st;
  CHECK (stat ("link1", &st) == 0 ? S_ISDIR (st.st_mode) : errno == ELOOP);
}

FIX (nested_links, 30, "stat() of nested links with \"..\" works, or fails")
{
  char file[PATH_MAX] = "!<symlink>", *path = file + strlen (file);
  CHECK (mkdir ("directory", 0755) == 0);
  CHECK (cygwin_conv_path (CCP_POSIX_TO_WIN_A, "directory", path, 1000) == 0);
  for (int i = 1; i < 20; i++)
    {
      char name[20], target[40];
      snprintf (name, sizeof name, "link%d", i);
      /* Two ways to make the last link: they need the most memory. */
      write_file (name, file, strlen (file) + 1);
      CHECK (SetFileAttributesW (windows_path (name), FILE_ATTRIBUTE_SYSTEM));
      CHECK (succeeds (start_child (follow_links, NULL)));
      CHECK (unlink (name) == 0);
      CHECK (symlink (path, name) == 0);
      CHECK (succeeds (start_child (follow_links, NULL)));
      CHECK (unlink (name) == 0);

      snprintf (target, sizeof target, "link%d/../directory", i + 1);
      CHECK (symlink (target, name) == 0);
    }
}
#endif
