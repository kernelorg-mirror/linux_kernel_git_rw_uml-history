# 
# Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

OBJ := um_drivers.o

CHAN_OBJS = chan_kern.o chan_user.o fd.o pty.o tty.o xterm.o 

OBJS = stdio_console.o stdio_console_user.o ssl.o ubd.o ubd_user.o \
	slip_kern.o slip_user.o ethertap_kern.o ethertap_user.o tuntap_kern.o \
	tuntap_user.o daemon_kern.o daemon_user.o net_kern.o net_user.o \
	mcast_user.o mcast_kern.o mconsole_kern.o mconsole_user.o \
	mmapper_kern.o $(CHAN_OBJS)

USER_OBJS = $(filter %_user.o,$(OBJS)) fd.o pty.o tty.o xterm.o

all : $(OBJ)

$(USER_OBJS) : %.o: %.c
	$(CC) $(CFLAGS_$@) $(USER_CFLAGS) -c -o $@ $<

$(OBJ): $(OBJS) $(export-objs)
	rm -f $@
	$(LD) $(LINKFLAGS) --start-group $^ --end-group -o $@

clean:
	rm -f $(OBJS) $(export-objs)

modules:

fastdep:

include $(TOPDIR)/Rules.make
