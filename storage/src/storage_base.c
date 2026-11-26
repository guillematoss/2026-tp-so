#include "storage_base.h"

t_configuracion_storage configuracion;
t_config *config = NULL;
FILE *archivo_filesystem = NULL;
FILE *archivo_journal = NULL;
pthread_mutex_t mutex_filesystem = PTHREAD_MUTEX_INITIALIZER;

void inicializar_storage(char* ruta_config) {
    config = iniciar_config(ruta_config);

    configuracion.puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    configuracion.log_level = config_get_string_value(config, "LOG_LEVEL");
    configuracion.path_storage = config_get_string_value(config, "PATH_STORAGE");
    configuracion.cant_bloques = config_get_int_value(config, "CANT_BLOQUES");
    configuracion.tam_bloque = config_get_int_value(config, "TAM_BLOQUE");
    configuracion.bloques_directorio = config_get_int_value(config, "BLOQUES_DIRECTORIO");
    configuracion.retardo_acceso_bloque = config_get_int_value(config, "RETARDO_ACCESO_BLOQUE");
    configuracion.retardo_commit = config_get_int_value(config, "RETARDO_COMMIT");
    if (config_has_property(config, "FLUSH_FILESYSTEM")) {
        char *valor_flush = config_get_string_value(config, "FLUSH_FILESYSTEM");
        configuracion.flush_filesystem = (strcmp(valor_flush, "TRUE") == 0 ||
                                          strcmp(valor_flush, "true") == 0 ||
                                          strcmp(valor_flush, "1") == 0);
    } else {
        configuracion.flush_filesystem = true;
    }

    iniciar_logger("storage.log", "STORAGE", config);
}

void finalizar_storage(void) {
    log_info(logger, "Finalizando STORAGE");

    if (archivo_journal != NULL) {
        fclose(archivo_journal);
        archivo_journal = NULL;
    }

    if (archivo_filesystem != NULL) {
        fclose(archivo_filesystem);
        archivo_filesystem = NULL;
    }

    config_destroy(config);
    log_destroy(logger);
}