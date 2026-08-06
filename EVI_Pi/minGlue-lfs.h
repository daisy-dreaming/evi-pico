/*  Glue functions for the minIni library, based on the C/C++ stdio library
 *
 *  Or better said: this file contains macros that maps the function interface
 *  used by minIni to the standard C/C++ file I/O functions.
 *
 *  By CompuPhase, 2008-2014
 *  This "glue file" is in the public domain. It is distributed without
 *  warranties or conditions of any kind, either express or implied.
 */

/* map required file I/O types and functions to the standard C library */

// COPY PASTE THIS FILE INTO MININI LIBRARY

#include <stdio.h>
#include <string.h>
#include "pico/sync.h"
#include "pico_lfs.h"

#ifndef LFS_SEEK_SET
#define LFS_SEEK_SET 0
#endif

extern struct lfs_config *lfs_cfg;
extern lfs_t lfs;

#define INI_FILETYPE                    lfs_file_t
#define ini_openread(filename,file)     ((lfs_file_open(&lfs,file,filename,LFS_O_RDONLY) >= 0) ? 1 : 0)
#define ini_openwrite(filename,file)    ((lfs_file_open(&lfs,file,filename,LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC) >= 0) ? 1 : 0)
#define ini_openrewrite(filename,file)  ((lfs_file_open(&lfs,file,filename,LFS_O_RDWR | LFS_O_CREAT) >= 0) ? 1 : 0)
#define ini_close(file)                 ((lfs_file_close(&lfs,file) >= 0) ? 1 : 0)
#define ini_read(buffer,size,file)      (((int) lfs_file_read(&lfs,file,buffer,(lfs_size_t)size) > 0) ? 1 : 0)
#define ini_write(buffer,file)          (((int) lfs_file_write(&lfs,file,buffer,(lfs_size_t) strlen(buffer)) >= 0) ? 1 : 0)
#define ini_rename(source,dest)         ((lfs_rename(&lfs,source,dest) >= 0) ? 1 : 0)
#define ini_remove(filename)            ((lfs_remove(&lfs,filename) >= 0) ? 1 : 0)

#define INI_FILEPOS                     lfs_soff_t
#define ini_tell(file,pos)              (*(pos) = lfs_file_tell(&lfs,file))
#define ini_seek(file,pos)              ((lfs_file_seek(&lfs,file,*pos,LFS_SEEK_SET) >= 0) ? 1 : 0)

/* for floating-point support, define additional types and functions */
#define INI_REAL                        float
#define ini_ftoa(string,value)          sprintf((string),"%f",(value))
#define ini_atof(string)                (INI_REAL)strtod((string),NULL)
