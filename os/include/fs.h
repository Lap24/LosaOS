/* Losa OS - in-memory file system (os/kernel/ramfs.c) */
#pragma once
#include "losa.h"

typedef struct FsNode {
    char name[48];
    bool dir;
    uint8_t *data; size_t size, cap;
    struct FsNode *parent, *child, *next;
} FsNode;

FsNode *fs_root(void);
FsNode *fs_find(const char *abs_path);
FsNode *fs_create(const char *abs_path, bool dir);       /* creates parents too */
int     fs_write(const char *abs_path, const void *d, size_t n);
int     fs_append(const char *abs_path, const void *d, size_t n);
int     fs_remove(const char *abs_path);
int     fs_rename(const char *abs_path, const char *newname);   /* same folder */
int     fs_move(const char *src, const char *dst);              /* dst = folder (move into) or new path */                 /* files + empty dirs  */
void    fs_normalize(const char *cwd, const char *path, char *out, size_t outsz);
void    fs_path_of(FsNode *n, char *out, size_t outsz);
size_t  fs_load_tar(const void *tar, size_t size);   /* returns number of entries processed */
size_t  fs_total_files(void);
const char *fs_text(const char *abs_path);               /* NUL-terminated data or NULL */
