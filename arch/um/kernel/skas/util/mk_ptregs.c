#include <asm/ptrace.h>

#define PRINT_REG(name, val) printf("#define UPT_%s %d\n", (name), (val))

int main(int argc, char **argv)
{
	printf("#ifndef __SKAS_PT_REGS_\n");
	printf("#define __SKAS_PT_REGS_\n");
	printf("#define UPT_FRAME_SIZE %d\n", FRAME_SIZE);
	PRINT_REG("IP", EIP);
	PRINT_REG("SP", UESP);
	PRINT_REG("EFLAGS", EFL);
	PRINT_REG("EAX", EAX);
	PRINT_REG("EBX", EBX);
	PRINT_REG("ECX", ECX);
	PRINT_REG("EDX", EDX);
	PRINT_REG("ESI", ESI);
	PRINT_REG("EDI", EDI);
	PRINT_REG("EBP", EBP);
	PRINT_REG("CS", CS);
	PRINT_REG("SS", SS);
	PRINT_REG("DS", DS);
	PRINT_REG("FS", FS);
	PRINT_REG("ES", FS);
	PRINT_REG("GS", GS);
	printf("#endif\n");
	return(0);
}

/*
 * Overrides for Emacs so that we follow Linus's tabbing style.
 * Emacs will notice this stuff at the end of the file and automatically
 * adjust the settings for this buffer only.  This must remain at the end
 * of the file.
 * ---------------------------------------------------------------------------
 * Local variables:
 * c-file-style: "linux"
 * End:
 */
