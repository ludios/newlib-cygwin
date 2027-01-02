/* d_type of a Unix domain socket made by a Windows program */
#include <winsock2.h>
#include <afunix.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  HMODULE h = LoadLibraryA ("ws2_32.dll");
  int (WSAAPI *startup) (WORD, LPWSADATA) = (void *) GetProcAddress (h, "WSAStartup");
  SOCKET (WSAAPI *sock) (int, int, int) = (void *) GetProcAddress (h, "socket");
  int (WSAAPI *bnd) (SOCKET, const struct sockaddr *, int) = (void *) GetProcAddress (h, "bind");
  WSADATA wsa;
  startup (0x202, &wsa);
  SOCKET s = sock (AF_UNIX, SOCK_STREAM, 0);
  SOCKADDR_UN addr = { AF_UNIX, "sockdir\\win.sock" };
  mkdir ("sockdir", 0700);
  unlink ("sockdir/win.sock");
  int res = bnd (s, (void *) &addr, sizeof addr);
  struct stat st;
  lstat ("sockdir/win.sock", &st);
  struct dirent *e;
  int type = -1;
  DIR *d = opendir ("sockdir");
  while ((e = readdir (d)))
    if (!strcmp (e->d_name, "win.sock"))
      type = e->d_type;
  closedir (d);
  unlink ("sockdir/win.sock");
  rmdir ("sockdir");
  printf ("%s: bind() = %d, d_type is %d, lstat() says S_IFMT 0%o; expected the same type, or DT_UNKNOWN (0)\n",
	  type && type != (st.st_mode & S_IFMT) >> 12 ? "BUG" : "ok", res, type,
	  st.st_mode & S_IFMT);
  return 0;
}
