# 
# Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

OBJ := um_drivers.o

CHAN_OBJS = chan_kern.o chan_user.o fd.o line.o port.o port_kern.o pty.o \
	tty.o xterm.o 

OBJS-y = 
OBJS-$(CONFIG_SSL) += ssl.o 
OBJS-$(CONFIG_UML_NET_SLIP) += slip_kern.o slip_user.o
OBJS-$(CONFIG_UML_NET_ETHERTAP) += ethertap_kern.o ethertap_user.o 
OBJS-$(CONFIG_UML_NET_TUNTAP) += tuntap_kern.o tuntap_user.o
OBJS-$(CONFIG_UML_NET_DAEMON) += daemon_kern.o daemon_user.o 
OBJS-$(CONFIG_UML_NET_MCAST) += mcast_user.o mcast_kern.o 
OBJS-$(CONFIG_UML_NET) += net_kern.o net_user.o 
OBJS-$(CONFIG_MCONSOLE) += mconsole_kern.o mconsole_user.o
OBJS-$(CONFIG_MMAPPER) += mmapper_kern.o 
OBJS-$(CONFIG_BLK_DEV_UBD) += ubd.o ubd_user.o 

OBJS = stdio_console.o $(OBJS-y) $(CHAN_OBJS)

USER_OBJS = $(filter %_user.o,$(OBJS)) fd.o pty.o socket.o tty.o xterm.o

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
