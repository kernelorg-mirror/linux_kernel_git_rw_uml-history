include arch/$(ARCH)/Makefile-$(SUBARCH)

EXTRAVERSION := $(EXTRAVERSION)-1um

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

CFLAGS += $(DEBUG) $(PROFILE) $(COVER) -U__$(SUBARCH)__ -D__arch_um__ \
	-fwritable-strings -DSUBARCH=\"$(SUBARCH)\" -DNESTING=$(NESTING)

LINKFLAGS += -r

SUBDIRS += $(ARCH_DIR)/drivers $(ARCH_DIR)/kernel $(ARCH_DIR)/sys-$(SUBARCH)

LIBS += $(ARCH_DIR)/kernel/um.a $(ARCH_DIR)/drivers/um_drivers.o \
	$(ARCH_DIR)/sys-$(SUBARCH)/sys.o

KERN_SYMLINKS = semaphore.c old-checksum.c checksum.S

$(ARCH_DIR)/link.ld:
	m4 -DSTART=$(shell echo $$((($(NESTING) + 1) * $(START_ADDR)))) \
	   -DSUBARCH=$(SUBARCH)	$(ARCH_DIR)/link.ld.in > $(ARCH_DIR)/link.ld

FLOAT_USERS = __mktime_internal __strtold_internal _IO_vfprintf __printf_fp \
	__printf_fphex isinfl __isnanl __strtof_internal __strtod_internal \
	__mpn_extract_long_double __mpn_construct_double

FLOAT_WRAPS = $(FLOAT_USERS:%=-Wl,--wrap,_%)

ARCH_SYMLINKS = include/asm-um/arch arch/um/include/sysdep

linux: $(ARCH_SYMLINKS) $(ARCH_DIR)/main.o vmlinux $(ARCH_DIR)/link.ld
	mv vmlinux vmlinux.o
	gcc -Wl,-T,$(ARCH_DIR)/link.ld $(LINK_PROFILE) -o linux -static \
		$(ARCH_DIR)/main.o vmlinux.o $(UM_LIBS)
	rm -f $(ARCH_DIR)/link.ld

fcheck: linux
	objdump -d linux | \
	grep -E '[0-9]+:' | \
	awk '{ x = $$1; \
	       $$1 = ""; \
	       for(i = 2;i <= NF;i++){ \
	           if($$i ~ /^[0-9a-f][0-9a-f]$$/) $$i = ""; \
		   else break; \
	       } \
	       if($$0 ~ /^[ ]*f/) printf "i sym 0x%s\n", x; \
	     }' | \
	sed 's/://' | \
	(echo set prompt ; echo set height 0 ; cat) | \
	gdb -x - -batch linux | \
	sed 's/.gdb.//' | \
	awk '{print $$1}' | \
	sort | \
	uniq

USER_CFLAGS = $(patsubst -I%,,$(CFLAGS))
USER_CFLAGS += -I../include

$(ARCH_DIR)/main.o: $(ARCH_DIR)/main.c
	gcc -D__KERNEL__ $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

archmrproper:
	rm -f linux x.i $(ARCH_SYMLINKS) include/asm \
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
	cd $(TOPDIR)/include/asm-um && ln -sf ../asm-$(SUBARCH) arch

arch/um/include/sysdep:
	cd $(TOPDIR)/arch/um/include && ln -sf sysdep-$(SUBARCH) sysdep

export	SUBARCH
