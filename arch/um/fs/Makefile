# 
# Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

OBJ := fs.o

subdir-$(CONFIG_HOSTFS) = hostfs

MOD_SUB_DIRS := $(subdir-m)
SUB_DIRS := $(subdir-y)

OBJS += $(join $(subdir-y),$(subdir-y:%=/%.o))

$(OBJ): $(OBJS)
	touch nothing.c
	$(CC) -c nothing.c
	rm -f $@
	$(LD) $(LINKFLAGS) --start-group nothing.o $^ --end-group -o $@

include $(TOPDIR)/Rules.make
