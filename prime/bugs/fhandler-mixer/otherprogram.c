/* A volume that one program sets through /dev/mixer must be the volume for all
   programs: the mixer belongs to the sound card.  A copy of this program sets
   it, then this one reads it. */
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("/dev/mixer", O_RDWR), vol, before = -1, after = -1;
  if (fd < 0)
    {
      perror ("/dev/mixer");
      return 1;
    }
  if (argc > 1)
    {
      vol = strtol (argv[1], NULL, 0);
      if (ioctl (fd, SOUND_MIXER_WRITE_VOLUME, &vol))
	perror ("write");
      if (ioctl (fd, SOUND_MIXER_READ_VOLUME, &after))
	perror ("read");
      printf ("other program: wrote %s, then read %#x\n", argv[1], after);
      return 0;
    }
  ioctl (fd, SOUND_MIXER_READ_VOLUME, &before);
  printf ("this program: volume before %#x\n", before);
  system ("cp -f otherprogram.exe setvolume.exe && ./setvolume 0x1e1e");
  ioctl (fd, SOUND_MIXER_READ_VOLUME, &after);
  if (after != 0x1e1e)
    printf ("BUG: this program still has volume %#x, expected 0x1e1e\n", after);
  else
    printf ("ok: this program has volume %#x, too\n", after);
  system ("./setvolume 0x6464; rm -f setvolume.exe");
  return 0;
}
