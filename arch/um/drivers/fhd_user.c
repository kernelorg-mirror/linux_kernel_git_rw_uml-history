/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/fcntl.h>

extern void panic(char *fmt, ...);

int open_fhd_fs(char *file, int *openflags)
{
	int fd;

	if((fd = open(file, *openflags, 0)) < 0){
		if((*openflags != O_RDWR) || 
		   ((errno != EROFS) && (errno != EACCES))) return(-errno);
		*openflags = O_RDONLY;
		if((fd = open(file, *openflags, 0)) < 0) return(-errno);
	}
	return(fd);
}

int lseek_fhd_fs(int fd, int offset)
{
	return(lseek(fd, offset, SEEK_SET));
}

int read_fhd_fs(int fd, char *buffer, int len)
{
	return(read(fd, buffer, len));
}

int write_fhd_fs(int fd, char *buffer, int len)
{
	return(write(fd, buffer, len));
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
