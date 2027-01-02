/* UNC paths whose server's name doesn't begin with a letter */
#include "launch.h"

int
main (int argc, char **argv)
{
  child (argc, argv);
  check ("p \"\\\\server\\share\\my file\"", "[p][\\\\server\\share\\my file]");
  check ("p \"\\\\192.168.1.5\\share\\my file\"",
	 "[p][\\\\192.168.1.5\\share\\my file]");
  check ("p \"\\\\?\\C:\\my dir\\x\"", "[p][\\\\?\\C:\\my dir\\x]");
  check ("p \\\\192.168.1.5\\share\\file(1)",
	 "[p][\\\\192.168.1.5\\share\\file(1)]");
}
