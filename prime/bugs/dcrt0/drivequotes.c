/* Escaped quotes in an argument that begins like a DOS path. This is how Python
   etc. write subprocess.run (['bash', '-c', 'C:/x/prog.exe "my file"']). */
#include "launch.h"

int
main (int argc, char **argv)
{
  child (argc, argv);
  check ("bash -c \"prog.exe \\\"my file\\\"\"",
	 "[bash][-c][prog.exe \"my file\"]");
  check ("bash -c \"C:/x/prog.exe \\\"my file\\\"\"",
	 "[bash][-c][C:/x/prog.exe \"my file\"]");
}
