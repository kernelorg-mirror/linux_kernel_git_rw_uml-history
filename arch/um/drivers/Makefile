# 
# Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

O_TARGET := um_drivers.o

M_OBJS = 
O_OBJS =

EXTRA_CFLAGS = -I../include

USER_CFLAGS = $(patsubst -I%,,$(CFLAGS))
USER_CFLAGS := $(patsubst -D__KERNEL__,,$(USER_CFLAGS))
USER_CFLAGS += $(EXTRA_CFLAGS)

ifeq ($(CONFIG_STDIO_CONSOLE), y)
  O_OBJS += stdio_console.o stdio_console_user.o
  CFLAGS_stdio_console.o := $(CFLAGS)
  CFLAGS_stdio_console_user.o := $(USER_CFLAGS)
endif

ifeq ($(CONFIG_SSL), y)
  O_OBJS += ssl.o ssl_user.o
  CFLAGS_ssl.o := $(CFLAGS)
  CFLAGS_ssl_user.o := $(USER_CFLAGS)
endif

ifeq ($(CONFIG_BLK_DEV_UBD),y)
  O_OBJS += ubd.o ubd_user.o
  CFLAGS_ubd.o := $(CFLAGS)
  CFLAGS_ubd_user.o := $(USER_CFLAGS)
endif

ifeq ($(CONFIG_NET_UMN), y)
  O_OBJS += umn_user.o umn_kern.o
  CFLAGS_umn_kern.o := $(CFLAGS)
  CFLAGS_umn_user.o := $(USER_CFLAGS)
endif

ifeq ($(CONFIG_NET_UM_ETH), y)
  O_OBJS += eth_kern.o eth_user.o
  CFLAGS_eth_kern.o := $(CFLAGS)
  CFLAGS_eth_user.o := $(USER_CFLAGS)
endif

override CFLAGS =

include $(TOPDIR)/Rules.make
