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

void *open_dir(char *path, int *err_out, unsigned long *pos_out)
{
	DIR *dir;

	dir = opendir(path);
	*err_out = errno;
	if(dir != NULL) *pos_out = telldir(dir);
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

void close_file(void *stream)
{
	close((int) stream);
}

void close_dir(void *stream)
{
	closedir(stream);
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
