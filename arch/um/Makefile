EXTRAVERSION = -1um

SUBARCH = i386

ARCH_DIR = $(TOPDIR)/arch/um

MAKEBOOT = $(MAKE) -C $(ARCH_DIR)/boot

DEBUG = -g

#COVER = -fprofile-arcs -ftest-coverage

#PROFILE = -pg -DPROFILING

#LINK_PROFILE = $(PROFILE) -Wl,--wrap,__monstartup

CFLAGS += $(DEBUG) $(PROFILE) $(COVER) -U__i386__ -D__arch_um__ \
	-fwritable-strings

CFLAGS := $(subst -fomit-frame-pointer,,$(CFLAGS))

LINKFLAGS += -r

SUBDIRS += $(ARCH_DIR)/drivers $(ARCH_DIR)/kernel 

LIBS += $(ARCH_DIR)/kernel/um.a $(ARCH_DIR)/drivers/um_drivers.o

KERN_SYMLINKS = semaphore.c old-checksum.c checksum.S

linux: include/asm/arch $(ARCH_DIR)/main.o vmlinux
	mv vmlinux vmlinux.o
	gcc -Wl,-T,$(ARCH_DIR)/link.ld $(LINK_PROFILE) -o linux -static \
		$(ARCH_DIR)/main.o vmlinux.o $(UM_LIBS)

archmrproper:

archclean:
	@$(MAKEBOOT) clean

archdep:
	@$(MAKEBOOT) dep

patch:
	rm -f linux x.i include/asm/arch include/asm \
		$(addprefix $(ARCH_DIR)/kernel/,$(KERN_SYMLINKS))
	rm -f `find . -name "*.orig" -print` `find . -name "*.rej" -print`
	-cd .. ; diff -Naur -X ../exclude-files orig um > ../um.diff
	make symlinks

include/asm/arch:
	cd $(TOPDIR)/include/asm-um ; ln -sf ../asm-$(SUBARCH) arch;
