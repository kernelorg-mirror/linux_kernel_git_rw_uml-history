# 
# Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

O_TARGET := fs.o

subdir-$(CONFIG_HOSTFS) = hostfs
subdir-$(CONFIG_HPPFS) = hppfs

obj-y += $(join $(subdir-y),$(subdir-y:%=/%.o))

include $(TOPDIR)/Rules.make

dep:

clean:

archmrproper:
