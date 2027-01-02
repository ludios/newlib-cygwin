/* path.c: test links, shortcuts and paths that are longer or stranger than what
   programs usually make

   Anybody can have made the files in an archive or on a network drive, also so
   that they do harm to whoever looks at them. */

#include "test.h"
#include <dirent.h>
#ifdef __CYGWIN__
#include <io.h>
#include <mntent.h>
#include <wchar.h>
#endif

enum { LEVELS = 18 };

/* The name of each level, 250 characters */
static const char *
level_name (void)
{
  static char name[251];
  memset (name, 'd', sizeof name - 1);
  return name;
}

/* Make a directory whose path has more than PATH_MAX characters, and go there.
   rm can't delete it, so use leave_deep_directory() in the same process. */
static void
enter_deep_directory (void)
{
  for (int i = 0; i < LEVELS; i++)
    {
      CHECK (mkdir (level_name (), 0755) == 0);
      CHECK (chdir (level_name ()) == 0);
    }
}

static void
leave_deep_directory (void)
{
  for (int i = 0; i < LEVELS; i++)
    {
      CHECK (chdir ("..") == 0);
      CHECK (rmdir (level_name ()) == 0);
    }
}

static void
look_at_cwd (void *arg UNUSED)
{
  struct stat cwd, link;
  char target[2 * PATH_MAX];
  CHECK (stat (".", &cwd) == 0);
  CHECK (stat ("/proc/self/cwd", &link) == 0);
  CHECK (cwd.st_ino == link.st_ino && cwd.st_dev == link.st_dev);
  CHECK (readlink ("/proc/self/cwd", target, sizeof target) == -1);
  CHECK (errno == ENAMETOOLONG);
}

FIX (long_cwd, 20, "/proc/self/cwd leads to a directory with a very long path")
{
  enter_deep_directory ();
  pid_t child = start_child (look_at_cwd, NULL);
  bool good = succeeds (child);
  leave_deep_directory ();
  CHECK (good);
}

static void
resolve_cwd (void *arg UNUSED)
{
  char buffer[2 * PATH_MAX], *path;
  memset (buffer, 'x', sizeof buffer);
  CHECK (realpath (".", buffer) == NULL && errno == ENAMETOOLONG);
  for (size_t i = PATH_MAX; i < sizeof buffer; i++)
    {
      CHECK (buffer[i] == 'x');
    }
  CHECK ((path = realpath (".", NULL)) && strlen (path) > PATH_MAX);
  free (path);
}

FIX (long_realpath, 20, "realpath() never writes more than PATH_MAX bytes")
{
  enter_deep_directory ();
  pid_t child = start_child (resolve_cwd, NULL);
  bool good = succeeds (child);
  leave_deep_directory ();
  CHECK (good);
}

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

FIX (long_disk_name, 10, "a disk's name can't have 256 characters or more")
{
  for (int length = 256; length < 4000; length += length / 4)
    {
      char path[PATH_MAX] = "/dev/disk/by-id/";
      struct stat st;
      memset (path + strlen (path), 'a', length);
      CHECK (stat (path, &st) == -1);
      CHECK (errno == ENAMETOOLONG || errno == ENOENT);
    }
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

/* Turn a new file or directory into a reparse point.  It is deleted when the
   handle is closed, because rm can't delete it if Cygwin can't read it. */
static HANDLE
make_reparse_point (const char *name, bool directory, DWORD tag,
		    const void *data, WORD size)
{
  static struct
  {
    DWORD tag;
    WORD size, reserved;
    char data[16376];
  } point;
  wchar_t *path = windows_path (name);
  DWORD done;
  point.tag = tag;
  point.size = size;
  memcpy (point.data, data, size);
  CHECK (!directory || CreateDirectoryW (path, NULL));
  HANDLE h = CreateFileW (path, GENERIC_READ | GENERIC_WRITE | DELETE,
			  FILE_SHARE_READ | FILE_SHARE_WRITE
			  | FILE_SHARE_DELETE, NULL,
			  directory ? OPEN_EXISTING : CREATE_NEW,
			  FILE_FLAG_OPEN_REPARSE_POINT
			  | FILE_FLAG_BACKUP_SEMANTICS
			  | FILE_FLAG_DELETE_ON_CLOSE, NULL);
  CHECK (h != INVALID_HANDLE_VALUE);
  CHECK (DeviceIoControl (h, FSCTL_SET_REPARSE_POINT, &point, 8 + size, NULL,
			  0, &done, NULL));
  free (path);
  return h;
}

static void
check_heaps (void)
{
  HANDLE heaps[100];
  int count = GetProcessHeaps (100, heaps);
  for (int i = 0; i < count; i++)
    {
      CHECK (HeapValidate (heaps[i], HEAP_NO_SERIALIZE, NULL));
    }
}

#ifndef IO_REPARSE_TAG_LX_SYMLINK
#define IO_REPARSE_TAG_LX_SYMLINK 0xa000001d
#endif

FIX (long_wsl_link, 20, "a WSL symlink with a long target overflows no buffer")
{
  static struct
  {
    DWORD version;
    char target[16372];
  } data = { 2, "" };
  static const int lengths[] = { 16372, 8000, PATH_MAX, PATH_MAX - 1 };
  char target[2 * PATH_MAX];
  struct stat st;
  memset (data.target, 'A', sizeof data.target);
  CHECK (stat ("/", &st) == 0);
  check_heaps ();
  for (int i = 0; i < 4; i++)
    {
      HANDLE h = make_reparse_point ("link", false, IO_REPARSE_TAG_LX_SYMLINK,
				     &data, 4 + lengths[i]);
      int result = lstat ("link", &st);
      check_heaps ();
      /* Nobody needs the longest one, which Linux can't make. */
      CHECK (result == 0 ? S_ISLNK (st.st_mode) : lengths[i] > 8000);
      ssize_t length = readlink ("link", target, sizeof target);
      if (lengths[i] < PATH_MAX)
	{
	  CHECK (length == lengths[i]);
	  CHECK (memcmp (target, data.target, length) == 0);
	}
      else
	{
	  CHECK (length == -1 && (result != 0 || errno == ENAMETOOLONG));
	}
      CloseHandle (h);
    }
}

FIX (empty_wsl_link, 10, "a WSL symlink without a target does no harm")
{
  struct stat st;
  for (int size = 0; size < 5; size++)
    {
      HANDLE h = make_reparse_point ("link", false, IO_REPARSE_TAG_LX_SYMLINK,
				     "\2\0\0\0", size);
      CHECK (stat ("link", &st) == -1);
      lstat ("link", &st);
      CloseHandle (h);
    }
}

static void
look_through_junction (void *directory)
{
  struct stat st;
  char target[2 * PATH_MAX];
  CHECK (chdir (directory) == 0);
  CHECK (lstat ("junction", &st) == 0 && S_ISLNK (st.st_mode));
  CHECK (readlink ("junction", target, sizeof target) == -1);
  CHECK (errno == ENAMETOOLONG);
  CHECK (stat ("junction/file", &st) == 0 && S_ISREG (st.st_mode));
  CHECK (stat ("junction/nothing", &st) == -1 && errno == ENOENT);

  DIR *d = opendir (".");
  int count = 0;
  CHECK (d);
  errno = 0;
  while (readdir (d))
    {
      count++;
    }
  CHECK (errno == 0 && count == 5);
}

FIX (long_junction, 20, "a junction can lead to a directory with a very long path")
{
  char *top = getcwd (NULL, 0);
  write_file ("zzz", "", 0);
  enter_deep_directory ();
  write_file ("file", "", 0);

  static struct
  {
    WORD target_offset, target_size, name_offset, name_size;
    wchar_t target[8000];
  } data;
  wchar_t *path = windows_path (".");
  size_t length = wcslen (path);
  CHECK (length > PATH_MAX && length < 8000 - 2);
  CHECK (wcsncmp (path, L"\\\\?\\", 4) == 0);
  wcscpy (data.target, path);
  data.target[1] = L'?';
  data.target_size = length * 2;
  data.name_offset = length * 2 + 2;
  char name[PATH_MAX];
  snprintf (name, sizeof name, "%s/junction", top);
  HANDLE h = make_reparse_point (name, true, IO_REPARSE_TAG_MOUNT_POINT, &data,
				 8 + length * 2 + 4);
  bool good = succeeds (start_child (look_through_junction, top));
  CloseHandle (h);
  CHECK (unlink ("file") == 0);
  leave_deep_directory ();
  CHECK (good);
}

FIX (old_link, 10, "an old symlink file doesn't need a NUL after its target")
{
  static const char file[] = "!<symlink>foo";
  write_file ("old", file, strlen (file));
  CHECK (SetFileAttributesW (windows_path ("old"), FILE_ATTRIBUTE_SYSTEM));
  for (int i = 0; i < 3; i++)
    {
      /* This leaves its long target in the buffers of the DLL. */
      char target[PATH_MAX], name[10];
      memset (target, 'A', 1000);
      target[1000] = 0;
      snprintf (name, sizeof name, "link%d", i);
      CHECK (symlink (target, name) == 0);
      check_link (name, target);
      check_link ("old", "foo");
    }
}

/* A path that Cygwin doesn't support, for strings in C */
#define BAD_PATH "\\\\?\\Volume{01234567-89ab-cdef-0123-456789abcdef}\\x"

FIX (bad_windows_path, 10, "realpath() of a path that Cygwin doesn't support")
{
  char buffer[PATH_MAX];
  CHECK (access ("/etc/fstab", F_OK) == 0);
  CHECK (realpath (BAD_PATH, buffer) == NULL);
}

/* Convert a list of paths with buffers of all sizes that are too small, then
   with one of the right size. */
static void
convert_list (cygwin_conv_path_t type, const char *list, ssize_t char_size)
{
  char buffer[1000], result[1000];
  CHECK (cygwin_conv_path_list (type, list, result, sizeof result) == 0);
  ssize_t size = char_size == 1 ? strlen (result) + 1
				: (wcslen ((wchar_t *) result) + 1) * 2;
  CHECK (size > 20 && size < 900);
  for (ssize_t i = char_size; i <= size; i += char_size)
    {
      memset (buffer, 'x', sizeof buffer);
      ssize_t result = cygwin_conv_path_list (type, list, buffer, i);
      CHECK (i < size ? result == -1 && errno == ENOSPC : result == 0);
      for (size_t j = i; j < sizeof buffer; j++)
	{
	  CHECK (buffer[j] == 'x');
	}
    }
  CHECK (memcmp (buffer, result, size) == 0);
}

FIX (path_list_size, 10, "cygwin_conv_path_list() respects the buffer's size")
{
  convert_list (CCP_POSIX_TO_WIN_A, "/tmp:/etc:/usr/bin", 1);
  convert_list (CCP_POSIX_TO_WIN_W, "/tmp:/etc:/usr/bin", 2);
  convert_list (CCP_WIN_A_TO_POSIX, "C:\\Windows;C:\\b;D:\\", 1);
}

FIX (bad_path_in_list, 10, "cygwin_conv_path_list() fails for a bad path")
{
  char buffer[1000];
  CHECK (cygwin_conv_path (CCP_WIN_A_TO_POSIX, BAD_PATH, buffer, sizeof buffer)
	 == -1 && errno == EINVAL);
  CHECK (cygwin_conv_path_list (CCP_WIN_A_TO_POSIX, "C:\\a;" BAD_PATH ";C:\\b",
				buffer, sizeof buffer)
	 == -1 && errno == EINVAL);
}

TEST (long_list, 20, "cygpath converts long lists of paths")
{
  enum { COUNT = 1500 };
  static char command[50000] = "cygpath -wp /", output[50000];
  for (int i = 1; i < COUNT; i++)
    {
      strcat (command, ":/cygdrive/c/01234567");
    }
  FILE *pipe = popen (command, "r");
  CHECK (pipe && fgets (output, sizeof output, pipe) && pclose (pipe) == 0);
  /* Each has 11 characters, and a semicolon or newline. */
  CHECK (strlen (output) == strcspn (output, ";") + 1 + (COUNT - 1) * 12);
}

/* Start a program as a Windows program does, and check what it prints, usually
   its PATH. */
static void
check_output (const wchar_t *path, const wchar_t *program,
	      const wchar_t *arguments, const char *expected)
{
  STARTUPINFOW start = { .cb = sizeof start, .dwFlags = STARTF_USESTDHANDLES };
  PROCESS_INFORMATION process;
  wchar_t command[200];
  char output[1000];
  size_t length = 0;
  ssize_t count;
  int fds[2];
  wcscpy (command, arguments);
  CHECK (pipe (fds) == 0);
  CHECK (SetEnvironmentVariableW (L"PATH", path));
  start.hStdInput = GetStdHandle (STD_INPUT_HANDLE);
  start.hStdOutput = start.hStdError = (HANDLE) _get_osfhandle (fds[1]);
  CHECK (CreateProcessW (program, command, NULL, NULL, TRUE, 0, NULL, NULL,
			 &start, &process));
  close (fds[1]);
  while ((count = read (fds[0], output + length, sizeof output - 1 - length))
	 > 0)
    {
      length += count;
    }
  CHECK (count == 0 && length > 0 && output[length - 1] == '\n');
  output[length - 1] = 0;
  if (strcmp (output, expected) != 0)
    {
      fprintf (stderr, "        PATH=%ls became %s\n", path, output);
      CHECK (!"the right PATH");
    }
  close (fds[0]);
}

static void
check_path (const wchar_t *path, const char *expected)
{
  check_output (path, windows_path ("/usr/bin/printenv.exe"), L"printenv PATH",
		expected);
}

FIX (quotes_in_path, 20, "quotes in the Windows PATH neither cut nor add paths")
{
  check_path (L"C:\\Windows;\"C:\\Program Files\\\";C:\\b\\",
	      "/cygdrive/c/Windows:/cygdrive/c/Program Files:/cygdrive/c/b");
  check_path (L"C:\\Windows;C:\\\"Program Files\"\\a;C:\\b",
	      "/cygdrive/c/Windows:/cygdrive/c/Program Files/a:/cygdrive/c/b");
  /* A semicolon can be part of a path. */
  check_path (L"C:\\Windows;\"C:\\a;b\";C:\\b",
	      "/cygdrive/c/Windows:/cygdrive/c/a;b:/cygdrive/c/b");
  /* One without a partner */
  check_path (L"C:\\Windows;\";C:\\b", "/cygdrive/c/Windows:/cygdrive/c/b");
  check_path (L"C:\\Windows;\"C:\\Program Files;C:\\b",
	      "/cygdrive/c/Windows:/cygdrive/c/Program Files:/cygdrive/c/b");
  check_path (L"C:\\Windows;C:\\b\"", "/cygdrive/c/Windows:/cygdrive/c/b");
}

FIX (bad_path_in_path, 20, "Windows programs still get all of a bad PATH")
{
  check_output (L"C:\\Windows;;" BAD_PATH L";C:\\b",
		windows_path ("/usr/bin/sh.exe"),
		L"sh -c \"/cygdrive/c/Windows/System32/cmd /c echo %PATH%\"",
		"C:\\Windows;;" BAD_PATH ";C:\\b\r");
}

/* Instead of GetVolumePathNamesForVolumeNameW(): say that each volume is mounted
   in a folder with a long name, too. */
static BOOL WINAPI
get_long_folder (LPCWSTR volume UNUSED, LPWCH paths, DWORD size UNUSED,
		 PDWORD length)
{
  DWORD end = swprintf (paths, 1000, L"C:\\%0200d\\", 0);
  for (DWORD i = 3; i < end - 1; i++)
    {
      paths[i] = 0x4e2d;
    }
  paths[end + 1] = 0;
  *length = end + 2;
  return TRUE;
}

FIX (volume_in_folder, 20, "getmntent() copes with a volume in a long folder")
{
  /* mov rax, get_long_folder; jmp rax */
  unsigned char code[12] = { 0x48, 0xb8, [10] = 0xff, 0xe0 };
  void *target = get_long_folder;
  void *function = GetProcAddress (GetModuleHandleA ("kernel32"),
				   "GetVolumePathNamesForVolumeNameW");
  struct mntent *entry;
  int found = 0;
  DWORD old;
  memcpy (code + 2, &target, sizeof target);
  CHECK (VirtualProtect (function, sizeof code, PAGE_EXECUTE_READWRITE, &old));
  memcpy (function, code, sizeof code);

  FILE *mounts = setmntent (MOUNTED, "r");
  while ((entry = getmntent (mounts)))
    {
      /* Each of the 200 characters needs 3 bytes. */
      if (strlen (entry->mnt_fsname) == 603)
	{
	  CHECK (strncmp (entry->mnt_fsname, "C:/\u4e2d", 6) == 0);
	  CHECK (strncmp (entry->mnt_dir, "/cygdrive/c/\u4e2d", 15) == 0);
	  CHECK (strlen (entry->mnt_dir) == 612);
	  found++;
	}
    }
  CHECK (found > 0);
}
#endif
