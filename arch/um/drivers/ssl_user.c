/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <unistd.h>
#include <errno.h>
#include "user.h"
#include "ssl.h"

int ssl_read(int fd, int line)
{
	int n, count = 0;
	char ch;

	while((n = read(fd, &ch, sizeof(ch))) == sizeof(ch)){
		ssl_receive_char(line, ch);
		count++;
	}
	if(n < 0){
		if(errno == EIO){
			ssl_eof(line);
			return(0);
		}  
		else if(errno != EAGAIN){
			 printk("ssl_read read failed, errno = %d\n", errno);
			 return(-1);
		}
	}
	return(1);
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
