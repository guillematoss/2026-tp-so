#include "base.h"

t_log *logger = NULL;

t_config *iniciar_config(char *path_archivo_config) {
    t_config *config = config_create(path_archivo_config);
    if (!config) { //lucas(28/8):para evitar hacer el mismo chequeo en los demas modulos basiucamente
        fprintf(stderr, "Error config_create(\"%s\") (¿No existe el archivo?)\n", path_archivo_config);
        exit(EXIT_FAILURE);
    }
    return config;
}

void iniciar_logger(char *log_file, char *log_name, t_config *config) { //lucas(28/8): para no hardcodear y que de una vez lea el LOG_LEVEL de la config
    const t_log_level log_level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));
    logger = log_create(log_file, log_name, true, log_level);
    if (!logger) {
        fprintf(stderr, "Error log_create(\"%s\", \"%s\", ...)\n", log_file, log_name);
        exit(EXIT_FAILURE);
    }
}

void log_perror(const char *donde, const char *llamada) {
    log_error(logger, "%s: %s: %s", donde, llamada, strerror(errno));
}
