# Compile the tests.  ./build-dll and ./test-dll do this in the container:
#
#	make -C prime/tests cygwin CYGWIN=DIRECTORY
#	make -C prime/tests linux LINUX=DIRECTORY
#	make -C prime/tests winsup WINSUP=DIRECTORY BUILD=DIRECTORY
#
# "winsup" is Cygwin's own test suite, in winsup/testsuite, except for a few
# tests.  Its own Makefile can only run it on Windows, and needs all of Cygwin's
# utilities for that.  BUILD is where Cygwin was built, because the installed
# libcygwin.a doesn't have its newest functions.

CC = x86_64-pc-cygwin-gcc
CFLAGS = -std=gnu17 -O2 -Wall -Wextra
PROGRAMS = $(basename $(wildcard *.c))
# These don't use Cygwin's C library.
WINDOWS_PROGRAMS = $(basename $(wildcard windows/*.c))
HEADERS = $(wildcard *.h)

SUITE = ../../winsup/testsuite
SUITE_CFLAGS = -std=gnu17 -O1 -w -I$(CURDIR)/$(SUITE)/libltp/include \
	       -isystem $(CURDIR)/../../winsup/cygwin/include \
	       -isystem $(CURDIR)/../../newlib/libc/include
SUITE_LIBRARY = $(wildcard $(SUITE)/libltp/lib/*.c)
# ulimit01 doesn't compile.  winchild needs a Windows compiler, and win32 needs
# winchild.
SUITE_PROGRAMS = $(filter-out %/ulimit01 %/win32 %/winchild,\
		   $(patsubst $(SUITE)/winsup.api/%.c,%,\
		     $(shell find $(SUITE)/winsup.api -name '*.c')))

cygwin: $(PROGRAMS:%=$(CYGWIN)/%.exe) $(WINDOWS_PROGRAMS:%=$(CYGWIN)/%.exe)
linux: $(PROGRAMS:%=$(LINUX)/%)
winsup: $(SUITE_PROGRAMS:%=$(WINSUP)/%.exe)

$(CYGWIN)/%.exe: %.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -o $@ $< -lntdll -lwinmm

$(CYGWIN)/windows/%.exe: windows/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -nostdlib -Wl,-e,start -o $@ $< -lkernel32 -lgcc

$(LINUX)/%: %.c $(HEADERS)
	@mkdir -p $(@D)
	gcc $(CFLAGS) -o $@ $< -lm

$(WINSUP)/%.exe: $(SUITE)/winsup.api/%.c $(WINSUP)/libltp.a
	@mkdir -p $(@D)
	$(CC) $(SUITE_CFLAGS) -o $@ $< $(WINSUP)/libltp.a \
	  -L$(BUILD)/x86_64-pc-cygwin/winsup/cygwin -lntdll -lwinmm

$(WINSUP)/libltp.a: $(SUITE_LIBRARY)
	mkdir -p $(@D)/libltp
	cd $(@D)/libltp && $(CC) $(SUITE_CFLAGS) -c $(SUITE_LIBRARY:%=$(CURDIR)/%)
	x86_64-pc-cygwin-ar rcs $@ $(@D)/libltp/*.o

.PHONY: cygwin linux winsup
