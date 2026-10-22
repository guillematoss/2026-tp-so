#ifndef UTILS_BASE_H_
#define UTILS_BASE_H_
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/stat.h>
#include <stdbool.h>
#include <dirent.h>
#include <limits.h>

//commons
#include <commons/config.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/bitarray.h>
#include <commons/temporal.h>

#define TAMANIO_ARRAY_ESTATICO(array) ( sizeof(array) / sizeof(*(array)) )

/*El logger se usa en todos lados, si no fuera global habria que pasarlo como
parmetro a la mayoria de funciones del sistema */
extern t_log *logger;

t_config *iniciar_config(char *path_archivo_config);

// Requiere de un config inicializado con iniciar_config para poder leer el LOG_LEVEL
void iniciar_logger(char *log_file, char *log_name, t_config *config);
void log_perror(const char *donde, const char *llamada);

#endif
