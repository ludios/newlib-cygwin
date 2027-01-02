/* Each mq_open() and mq_close() leaves a handle open. */
#include <windows.h>
#include "common.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  DWORD before, after;
  mq_close (make ("/leak", 4, 64, 0));
  GetProcessHandleCount (GetCurrentProcess (), &before);
  for (int i = 0; i < 200; i++)
    mq_close (mq_open ("/leak", O_RDWR));
  GetProcessHandleCount (GetCurrentProcess (), &after);
  printf ("%s: %d more open handles after 200 times mq_open() and mq_close(), expected about 0\n",
	  after - before > 100 ? "BUG" : "ok", (int) (after - before));
  mq_unlink ("/leak");
}
