/* stat() on a named pipe below /proc/sys must not connect to its server.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include <windows.h>

static char name[100], path[200];
static OVERLAPPED ov;

static HANDLE
server (void)
{
  HANDLE h = CreateNamedPipeA (name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
			       PIPE_TYPE_BYTE | PIPE_WAIT, 1, 4096, 4096, 0, NULL);
  ov.hEvent = CreateEvent (NULL, TRUE, FALSE, NULL);
  if (ConnectNamedPipe (h, &ov) || GetLastError () != ERROR_IO_PENDING)
    printf ("ConnectNamedPipe: %lu\n", GetLastError ());
  return h;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  sprintf (name, "\\\\.\\pipe\\procsys-test-%d", getpid ());
  sprintf (path, "/proc/sys/Device/NamedPipe/procsys-test-%d", getpid ());
  HANDLE h = server ();
  struct stat st;
  int r = stat (path, &st);
  printf ("stat: %d, %s, mode %o\n", r, r ? strerror (errno) : "-", st.st_mode);
  int connected = WaitForSingleObject (ov.hEvent, 1000) == WAIT_OBJECT_0;
  char buf[10];
  DWORD n, err = 0;
  OVERLAPPED ov2 = { .hEvent = CreateEvent (NULL, TRUE, FALSE, NULL) };
  if (!ReadFile (h, buf, sizeof buf, &n, &ov2))
    err = GetLastError ();
  printf ("%s: after stat(), the server of the pipe %s, and its ReadFile() fails with error %lu, expected: it still waits for a client, error %d\n",
	  connected ? "BUG" : "ok", connected ? "has got a client" : "still waits", err, ERROR_PIPE_LISTENING);
  HANDLE c = CreateFileA (name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
  printf ("%s: then the real client's CreateFile() %s (error %lu), expected: works\n",
	  c == INVALID_HANDLE_VALUE ? "BUG" : "ok", c == INVALID_HANDLE_VALUE ? "fails" : "works", c == INVALID_HANDLE_VALUE ? GetLastError () : 0);
  int fd = open (path, O_RDWR);
  printf ("open: %d %s\n", fd, strerror (errno));
}
