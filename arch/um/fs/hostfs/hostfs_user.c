/* 
 * Copyright (C) 2000 Jeff Dike (jdike@karaya.com)
 * Licensed under the GPL
 */

#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>
#include "hostfs.h"
#include "user.h"

int stat_file(char *path, int *dev_out, int *mode_out, int *nlink_out,
	      int *uid_out, int *gid_out, unsigned long *size_out, 
	      unsigned long *atime_out, unsigned long *mtime_out, 
	      unsigned long *ctime_out, int *blksize_out, 
	      int *blocks_out)
{
	struct stat buf;

	if(stat(path, &buf) < 0) return(-errno);
	*dev_out = buf.st_dev;
	*mode_out = buf.st_mode;
	*nlink_out = buf.st_nlink;
	*uid_out = buf.st_uid;
	*gid_out = buf.st_gid;
	*size_out = buf.st_size;
	*atime_out = buf.st_atime;
	*mtime_out = buf.st_mtime;
	*ctime_out = buf.st_ctime;
	*blksize_out = buf.st_blksize;
	*blocks_out = buf.st_blocks;
	return(0);
}

enum hostfs_file_type file_type(const char *path)
{
	struct stat buf;

	if(stat(path, &buf) < 0) return(-errno);
	if(S_ISDIR(buf.st_mode)) return(HOSTFS_DIR);
	else return(HOSTFS_FILE);
}

int access_file(char *path, int r, int w, int x)
{
	int mode = 0;

	if(r) mode = R_OK;
	if(w) mode |= W_OK;
	if(x) mode |= X_OK;
	if(access(path, mode) != 0) return(-errno);
	else return(0);
}

int open_file(char *path, int r, int w)
{
	int mode = 0, fd;

	if(r && !w) mode = O_RDONLY;
	else if(!r && w) mode = O_WRONLY;
	else if(r && w) mode = O_RDWR;
	else panic("Impossible mode in open_file");
	fd = open(path, mode);
	if(fd < 0) return(-errno);
	else return(fd);
}

void *open_dir(char *path, int *err_out)
{
	DIR *dir;

	dir = opendir(path);
	*err_out = errno;
	if(dir == NULL) return(NULL);
	return(dir);
}

char *read_dir(void *stream, unsigned long *pos, int *len_out)
{
	DIR *dir = stream;
	struct dirent *ent;

	seekdir(dir, *pos);
	ent = readdir(dir);
	if(ent == NULL) return(NULL);
	*len_out = strlen(ent->d_name);
	*pos = telldir(dir);
	return(ent->d_name);
}

int read_file(int fd, unsigned long long *offset, char *buf, int len)
{
	int n;

	if(lseek(fd, *offset, SEEK_SET) != *offset)
		return(-errno);
	n = read(fd, buf, len);
	if(n < 0) return(-errno);
	*offset += n;
	return(n);
}

int lseek_file(int fd, unsigned long long offset, int whence)
{
	int off;

	off = lseek(fd, offset, whence);
	if(off < 0) return(-errno);
	return(off);
}

void close_file(void *stream)
{
	close((int) stream);
}

void close_dir(void *stream)
{
	closedir(stream);
}

int file_create(char *name, int ur, int uw, int ux, int gr, 
		int gw, int gx, int or, int ow, int ox)
{
	int mode, fd;

	mode = 0;
	mode |= ur ? S_IRUSR : 0;
	mode |= uw ? S_IWUSR : 0;
	mode |= ux ? S_IXUSR : 0;
	mode |= gr ? S_IRGRP : 0;
	mode |= gw ? S_IWGRP : 0;
	mode |= gx ? S_IXGRP : 0;
	mode |= or ? S_IROTH : 0;
	mode |= ow ? S_IWOTH : 0;
	mode |= ox ? S_IXOTH : 0;
	fd = open(name, O_CREAT, mode);
	if(fd < 0) return(-errno);
	close(fd);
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
