EXTRAVERSION := $(EXTRAVERSION)-1um

SUBARCH = i386

ARCH_DIR = $(TOPDIR)/arch/um

MAKEBOOT = $(MAKE) -C $(ARCH_DIR)/boot

ifeq ($(CONFIG_DEBUGSYM),y)
DEBUG = -g
CFLAGS := $(subst -fomit-frame-pointer,,$(CFLAGS))
endif

#COVER = -fprofile-arcs -ftest-coverage

#PROFILE = -pg -DPROFILING

#LINK_PROFILE = $(PROFILE) -Wl,--wrap,__monstartup

NESTING = 0

CFLAGS += $(DEBUG) $(PROFILE) $(COVER) -U__i386__ -D__arch_um__ \
	-fwritable-strings -DSUBARCH=\"$(SUBARCH)\" -DNESTING=$(NESTING)

LINKFLAGS += -r

SUBDIRS += $(ARCH_DIR)/drivers $(ARCH_DIR)/kernel 

LIBS += $(ARCH_DIR)/kernel/um.a $(ARCH_DIR)/drivers/um_drivers.o

KERN_SYMLINKS = semaphore.c old-checksum.c checksum.S

$(ARCH_DIR)/link.ld:
	m4 -DSTART=$(shell echo $$((($(NESTING) + 1) * 0x10000000))) \
		$(ARCH_DIR)/link.ld.in > $(ARCH_DIR)/link.ld

linux: include/asm-um/arch $(ARCH_DIR)/main.o vmlinux $(ARCH_DIR)/link.ld
	mv vmlinux vmlinux.o
	gcc -Wl,-T,$(ARCH_DIR)/link.ld $(LINK_PROFILE) -o linux -static \
		$(ARCH_DIR)/main.o vmlinux.o $(UM_LIBS)
	rm -f $(ARCH_DIR)/link.ld

archmrproper:
	rm -f linux x.i include/asm-um/arch include/asm \
		$(addprefix $(ARCH_DIR)/kernel/,$(KERN_SYMLINKS))

archclean:
	rm -f link.ld
	@$(MAKEBOOT) clean

archdep:
	@$(MAKEBOOT) dep

patch: distclean
	cd .. && { diff -Naur -X ../exclude-files orig um > ../um.diff || \
		   [ $$? = 1 ]; }

include/asm-um/arch:
	cd $(TOPDIR)/include/asm-um && ln -sf ../asm-$(SUBARCH) arch;

export	SUBARCH
