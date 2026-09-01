#include "plani_base.h"

t_configuracion_planificador configuracion;
//por las duds lo incializo
t_config *config = NULL;
int socket_placa = -1; //-1 pa decirle que aun no hay conexion por las dudas
int socket_storage = -1;

static uint32_t contador_de_jids = 0;
static pthread_mutex_t mutex_contador_de_jids = PTHREAD_MUTEX_INITIALIZER;

//-------

static void cargar_configuracion(const char *ruta_config){
    config = iniciar_config((char *)ruta_config);

    configuracion.puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    configuracion.ip_placa = config_get_string_value(config, "IP_PLACA");
    configuracion.puerto_placa = config_get_string_value(config, "PUERTO_PLACA");
    configuracion.ip_storage = config_get_string_value(config, "IP_STORAGE");
    configuracion.puerto_storage = config_get_string_value(config, "PUERTO_STORAGE");
    configuracion.nivel_de_log = config_get_string_value(config, "LOG_LEVEL");
    configuracion.algoritmo_planificacion = config_get_string_value(config, "ALGORITMO_PLANIFICACION");
    configuracion.quantum_rr = config_get_int_value(config, "RR_QUANTUM");
    configuracion.estimacion_inicial = config_get_int_value(config, "ESTIMACION_INICIAL");
    configuracion.alfa_hrrn = config_get_double_value(config, "HRRN_ALFA");
    configuracion.grado_multiprogramacion = config_get_int_value(config, "GRADO_MULTIPROGRAMACION");
    configuracion.path_datos = config_get_string_value(config, "PATH_DATOS");
    configuracion.retardo_loader = config_get_int_value(config, "RETARDO_LOADER");
    configuracion.path_reportes = config_get_string_value(config, "PATH_REPORTES");
}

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
//lucas(1/9): por tema de tener mas de un hilo, prefiero poner el contador con mutex
//por no ser una operacion atomico, y asi evitar perdidas
uint32_t proximo_jid(void) {
    pthread_mutex_lock(&mutex_contador_de_jids);
    uint32_t jid = contador_de_jids++;
    pthread_mutex_unlock(&mutex_contador_de_jids);
    return jid;
}

