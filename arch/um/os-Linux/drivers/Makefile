# 
# Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

O_TARGET := drivers.o

obj-y = 
obj-$(CONFIG_UML_NET_ETHERTAP) += ethertap_kern.o ethertap_user.o
obj-$(CONFIG_UML_NET_TUNTAP) += tuntap_kern.o tuntap_user.o

include $(TOPDIR)/Rules.make

USER_OBJS = $(filter %_user.o,$(obj-y))

$(USER_OBJS) : %.o: %.c
	$(CC) $(CFLAGS_$@) $(USER_CFLAGS) -c -o $@ $<
