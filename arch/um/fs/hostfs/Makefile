# 
# Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
# Licensed under the GPL
#

# struct stat64 changed the inode field name between 2.2 and 2.4 from st_ino
# to __st_ino.  It stayed in the same place, so as long as the correct name
# is used, hostfs compiled on 2.2 should work on 2.4 and vice versa.

STAT64_INO_FIELD := $(shell grep -q __st_ino /usr/include/bits/stat.h && \
				echo __)st_ino

USER_CFLAGS := $(USER_CFLAGS) -DSTAT64_INO_FIELD=$(STAT64_INO_FIELD)

O_TARGET := hostfs.o
obj-y = hostfs_kern.o hostfs_user.o
obj-m = $(O_TARGET)

USER_OBJS = $(filter %_user.o,$(obj-y))

include $(TOPDIR)/Rules.make

$(USER_OBJS) : %.o: %.c
	$(CC) $(CFLAGS_$@) $(USER_CFLAGS) -c -o $@ $<
