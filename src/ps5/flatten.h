#ifndef GARLIC_FLATTEN_H
#define GARLIC_FLATTEN_H
#include <stddef.h>
int flatten_single_save_directory(const char *files_dir, char *save_name,
                                  size_t save_name_size, const char *job_id, int worker_id);
#endif
