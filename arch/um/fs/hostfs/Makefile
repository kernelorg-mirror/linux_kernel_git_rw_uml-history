# 
# Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

EXTRA_CFLAGS += -I../../include
USER_CFLAGS = $(patsubst -I%,,$(CFLAGS))

O_TARGET := hostfs.o
O_OBJS   := 

ifneq ($(CONFIG_HOSTFS), n)
  O_TARGET := hostfs.o
  O_OBJS := hostfs_kern.o hostfs_user.o
  CFLAGS_hostfs_kern.o := $(CFLAGS)
  CFLAGS_hostfs_user.o := $(USER_CFLAGS)
endif

ifeq ($(CONFIG_HOSTFS), m)
  M_OBJS := $(O_TARGET)
endif

override CFLAGS =  

include $(TOPDIR)/Rules.make
