/* Losa OS - app repository + system updates (os/kernel/repo.c) */
#pragma once
#include "losa.h"

typedef struct { char id[24], name[32], version[12], category[16], file[64], desc[96]; } RepoApp;
#define REPO_MAX 64
#define REPO_DIR   "/var/lib/losa/repo"
#define APPS_DIR   "/apps"
#define UPDATES_DIR "/var/lib/losa/updates"

int  repo_list(RepoApp *out, int max);                         /* reads REPO_DIR/index.idk */
bool repo_installed(const char *id, char *ver, size_t vsz);    /* ver = installed version */
int  repo_install(const char *id, char *msg, size_t msz);      /* 0 ok */
int  repo_remove(const char *id, char *msg, size_t msz);
int  repo_upgrade_all(char *msg, size_t msz);                  /* returns number upgraded */
bool repo_has_update(const RepoApp *a);
const char *repo_source_note(void);                            /* text of REPO_DIR/SOURCE */

typedef struct { char file[64], version[16]; } SysUpdate;
const char *sys_version(void);
int  sys_updates(SysUpdate *out, int max);                     /* tars in UPDATES_DIR newer than the installed system */
int  sys_apply(const char *file, char *msg, size_t msz);       /* 0 ok: extracts tar over the file system */
int  vercmp(const char *a, const char *b);
