#ifndef STORAGE_BASE_H_
#define STORAGE_BASE_H_

#include <utils/base.h>
#include <utils/conexion.h>
#include <readline/readline.h>
#include <readline/history.h>

typedef struct {
    char* puerto_escucha;
    char* log_level;
    char* path_storage;
    int cant_bloques;
    int tam_bloque;
    int bloques_directorio;
    int retardo_acceso_bloque;
    int retardo_commit;
    bool flush_filesystem;
} t_configuracion_storage;

extern t_configuracion_storage configuracion;
extern t_config *config;
extern FILE *archivo_filesystem;
extern FILE *archivo_journal;
extern pthread_mutex_t mutex_filesystem;

void inicializar_storage(char *ruta_config);
void finalizar_storage(void);

#endif