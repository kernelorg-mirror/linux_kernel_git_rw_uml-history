OBJ = sys.o

.S.o:
	$(CC) $(AFLAGS) -D__ASSEMBLY__ -D__UM_PPC__ -c $< -o $*.o

OBJS = ptrace.o sigcontext.o semaphore.o checksum.o miscthings.o misc.o \
	ptrace_user.o
#bitops.o

EXTRA_CFLAGS = -I../include -I$(TOPDIR)/include

USER_CFLAGS := $(patsubst -I%,,$(CFLAGS))
USER_CFLAGS := $(patsubst -D__KERNEL__,,$(USER_CFLAGS)) $(EXTRA_CFLAGS)

all: $(OBJ)

$(OBJ): $(OBJS)
	rm -f $@
	$(LD) $(LINKFLAGS) --start-group $^ --end-group -o $@

ptrace.o: ptrace.c
	$(CC) $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

miscthings.o: miscthings.c
	$(CC) $(USER_CFLAGS) $(EXTRA_CFLAGS) -c -o $@ $<

semaphore.c:
	rm -f $@
	ln -s $(TOPDIR)/arch/ppc/kernel/$@ $@

checksum.S:
	rm -f $@
	ln -s $(TOPDIR)/arch/ppc/lib/$@ $@

#misc.S:
#	rm -f $@
#	ln -s $(TOPDIR)/arch/ppc/kernel/$@ $@

../kernel/ppc_asm.tmpl:
	rm -f $@
	ln -s $(TOPDIR)/arch/ppc/lib/$@ $@
	ln -s $(TOPDIR)/arch/ppc/lib/$@ ./

ppc_asm.h:
	rm -f $@
	ln -s $(TOPDIR)/arch/ppc/kernel/$@ $@

mk_defs.c:
	rm -f $@
	ln -s $(TOPDIR)/arch/ppc/kernel/$@ $@

ppc_defs.head:
	rm -f $@
	ln -s $(TOPDIR)/arch/ppc/kernel/$@ $@

ppc_defs.h: mk_defs.c ppc_defs.head \
		$(TOPDIR)/include/asm-ppc/mmu.h \
		$(TOPDIR)/include/asm-ppc/processor.h \
		$(TOPDIR)/include/asm-ppc/pgtable.h \
		$(TOPDIR)/include/asm-ppc/ptrace.h
#	$(CC) $(CFLAGS) -S mk_defs.c
	cp ppc_defs.head ppc_defs.h
# for bk, this way we can write to the file even if it's not checked out
	echo '#define THREAD 608' >> ppc_defs.h
	echo '#define PT_REGS 8' >> ppc_defs.h
	echo '#define CLONE_VM 256' >> ppc_defs.h
#	chmod u+w ppc_defs.h
#	grep '^#define' mk_defs.s >> ppc_defs.h
#	rm mk_defs.s

asm:
	rm -f $@
	ln -s $(TOPDIR)/include/asm-ppc $@

checksum.o: checksum.S ../kernel/ppc_asm.tmpl
	rm -f asm
	ln -s $(TOPDIR)/include/asm-ppc $@
	$(CC) -I. $(AFLAGS) -D__ASSEMBLY__ -D__UM_PPC__ -c $< -o $*.o
	rm -f asm

misc.o: misc.S ../kernel/ppc_asm.tmpl ppc_asm.h ppc_defs.h
	rm -f asm
	ln -s $(TOPDIR)/include/asm-ppc asm
	$(CC) -I. $(AFLAGS) -D__ASSEMBLY__ -D__UM_PPC__ -c $< -o $*.o
	rm -f asm

clean:
	rm -f $(OBJS)

fastdep:

modules:

include $(TOPDIR)/Rules.make
