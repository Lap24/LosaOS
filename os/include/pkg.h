/* Losa OS - package list (.idk) parser, shared by installer and app store */
#pragma once
#include "losa.h"

#define PKG_MAX 64
typedef struct {
    char name[32], version[16], category[16], flags[16], source[64], desc[96];
    bool required;      /* flags contains "required" */
    bool is_default;    /* flags contains "default"  */
} Package;
typedef struct { char name[24], url[96]; } PkgRepo;

int  pkg_load(const char *abs_path, Package *out, int max);     /* returns count */
int  pkg_repos(const char *abs_path, PkgRepo *out, int max);
bool pkg_in_list(const char *abs_list_path, const char *name);  /* name present in list file */
void pkg_list_add(const char *abs_list_path, const char *name);
void pkg_list_remove(const char *abs_list_path, const char *name);
