# 
# Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

EXTRA_CFLAGS += -I../../include
USER_CFLAGS := $(patsubst -I%,,$(CFLAGS))
USER_CFLAGS := $(patsubst -D__KERNEL__,,$(USER_CFLAGS))

O_TARGET :=
obj-y   := 

ifneq ($(CONFIG_HOSTFS), n)
  O_TARGET := hostfs.o
  obj-y := hostfs_kern.o hostfs_user.o
  CFLAGS_hostfs_kern.o := $(CFLAGS)
  CFLAGS_hostfs_user.o := $(USER_CFLAGS)
endif

ifeq ($(CONFIG_HOSTFS), m)
  obj-m := $(O_TARGET)
endif

override CFLAGS =  

include $(TOPDIR)/Rules.make
