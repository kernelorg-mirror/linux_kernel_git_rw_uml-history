# 
# Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

O_TARGET = drivers.o

CHAN_OBJS = chan_kern.o chan_user.o line.o 

obj-y = 
obj-$(CONFIG_SSL) += ssl.o 
obj-$(CONFIG_UML_NET_SLIP) += slip_kern.o slip_user.o
obj-$(CONFIG_UML_NET_DAEMON) += daemon_kern.o daemon_user.o 
obj-$(CONFIG_UML_NET_MCAST) += mcast_user.o mcast_kern.o 
obj-$(CONFIG_UML_NET) += net_kern.o net_user.o 
obj-$(CONFIG_MCONSOLE) += mconsole_kern.o mconsole_user.o
obj-$(CONFIG_MMAPPER) += mmapper_kern.o 
obj-$(CONFIG_BLK_DEV_UBD) += ubd.o ubd_user.o 
obj-$(CONFIG_HOSTAUDIO) += hostaudio_kern.o hostaudio_user.o
obj-$(CONFIG_FD_CHAN) += fd.o 
obj-$(CONFIG_NULL_CHAN) += null.o 
obj-$(CONFIG_PORT_CHAN) += port.o port_kern.o
obj-$(CONFIG_PTY_CHAN) += pty.o
obj-$(CONFIG_TTY_CHAN) += tty.o 
obj-$(CONFIG_XTERM_CHAN) += xterm.o 
obj-$(CONFIG_UML_WATCHDOG) += harddog.o harddog_user.o

obj-y += stdio_console.o $(CHAN_OBJS)

USER_OBJS = $(filter %_user.o,$(obj-y)) fd.o null.o port.o pty.o tty.o xterm.o

include $(TOPDIR)/Rules.make

$(USER_OBJS) : %.o: %.c
	$(CC) $(CFLAGS_$@) $(USER_CFLAGS) -c -o $@ $<

clean:

modules:

fastdep:

dep:

archmrproper:

