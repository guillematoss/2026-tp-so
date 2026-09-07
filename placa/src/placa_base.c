#include "placa_base.h"
#include "placa_mem_instrucciones.h"
#include "placa_mem_usuario.h"

t_config *config = NULL;

void inicializar_placa(const char *ruta_config) {
    config = iniciar_config((char *)ruta_config);
    iniciar_logger("placa.log", "PLACA", config);
    instrucciones_inicializar(); //esta en memoria de instruc
    memoria_usuario_inicializar(); //esta en memoria de usuario
    log_info(logger, "Placa inicializada correctamente");
}

void finalizar_placa(void) {
    log_info(logger, "Finalizando Placa");
    instrucciones_destruir(); //esta en memoria de instruc
    memoria_usuario_destruir(); //esta en memoria de usuario
    log_destroy(logger);
    config_destroy(config);
}