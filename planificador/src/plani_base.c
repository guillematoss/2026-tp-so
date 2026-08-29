#include "plani_base.h"
//por las duds lo incializo
t_config *config = NULL;
int socket_placa = -1; //-1 pa decirle que aun no hay conexion por las dudas
int socket_storage = -1;

void inicializar_planificador(const char *ruta_config) {
    config = iniciar_config((char *)ruta_config);
    iniciar_logger("planificador.log", "Planificador", config); //lo de base :P
}

void finalizar_planificador(void) {
    if (socket_placa != -1) liberar_conexion(socket_placa);
    if (socket_storage != -1) liberar_conexion(socket_storage);
    log_destroy(logger);
    config_destroy(config);
}