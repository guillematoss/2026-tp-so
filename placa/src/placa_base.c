#include "placa_base.h"

t_config *config = NULL;

void inicializar_placa(const char *ruta_config) {
    config = iniciar_config((char *)ruta_config);
    iniciar_logger("placa.log", "PLACA", config);
    log_info(logger, "Placa inicializada correctamente");
}

void finalizar_placa(void) {
    log_info(logger, "Finalizando Placa");
    log_destroy(logger);
    config_destroy(config);
}