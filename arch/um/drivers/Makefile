# 
# Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

OBJ = um_drivers.o

M_OBJS = 

OBJS = 

EXTRA_CFLAGS += -I../include

USER_CFLAGS = $(patsubst -I%,,$(CFLAGS))
USER_CFLAGS += -I../include

ifeq ($(CONFIG_STDIO_CONSOLE), y)
  OBJS += stdio_console.o stdio_console_user.o
endif

ifeq ($(CONFIG_SSL), y)
  OBJS += ssl.o ssl_user.o
endif

ifeq ($(CONFIG_BLK_DEV_UBD),y)
  OBJS += ubd.o ubd_user.o
endif

ifeq ($(CONFIG_NET_UMN), y)
  OBJS += umn_user.o umn_kern.o
endif

ifeq ($(CONFIG_NET_UM_ETH), y)
  OBJS += eth_kern.o eth_user.o
endif

all: $(OBJ)

$(OBJ): $(OBJS)
	rm -f $@
	$(LD) $(LINKFLAGS) --start-group $^ --end-group -o $@

ubd_user.o : ubd_user.c
	gcc -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

ssl_user.o : ssl_user.c
	gcc -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

stdio_console_user.o : stdio_console_user.c
	gcc -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

umn_user.o : umn_user.c
	gcc -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

eth_user.o : eth_user.c
	gcc -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS) $(OX_OBJS)

fastdep:

modules:

include $(TOPDIR)/Rules.make
