OBJ = sys.o

OBJS = bugs.o checksum.o extable.o fault.o ldt.o old-checksum.o ptrace.o \
	ptrace_user.o semaphore.o sigcontext.o syscalls.o sysrq.o
export-objs = ksyms.o

USER_OBJS = bugs.o ldt.o ptrace_user.o sigcontext.o fault.o

SYMLINKS = semaphore.c old-checksum.c checksum.S extable.c

all: $(OBJ)

$(OBJ): $(OBJS) $(export-objs)
	rm -f $@
	$(LD) $(LINKFLAGS) --start-group $^ --end-group -o $@

$(USER_OBJS) : %.o: %.c
	$(CC) $(CFLAGS_$@) $(USER_CFLAGS) -c -o $@ $<

checksum.S old-checksum.c: 
	-rm -f $@
	-ln -s $(TOPDIR)/arch/i386/lib/$@ $@

semaphore.c:
	-rm -f $@
	-ln -s $(TOPDIR)/arch/i386/kernel/$@ $@

extable.c:
	-rm -f $@
	-ln -s $(TOPDIR)/arch/i386/mm/$@ $@

clean:
	rm -f $(OBJS) $(export-objs)

fastdep:

dep:

archmrproper:
	rm -f $(SYMLINKS)

archclean:
	rm -f link.ld
	@$(MAKEBOOT) clean

archdep:
	@$(MAKEBOOT) dep

modules:

include $(TOPDIR)/Rules.make
