#ifndef PLANI_BASE_H_
#define PLANI_BASE_H_

#include <utils/base.h>
#include <utils/conexion.h>
#include <utils/registros.h>


//lucas(1/9): para evitar mas que nada tener varias variables globales separadas, prefiero agruparlas
//de paso siento que es mas comodo a la larga
typedef struct {
    char *puerto_escucha;
    char *ip_placa;
    char *puerto_placa;
    char *ip_storage;
    char *puerto_storage;
    char *nivel_de_log;
    char *algoritmo_planificacion;
    uint32_t quantum_rr;
    uint32_t estimacion_inicial;
    double alfa_hrrn;
    uint32_t grado_multiprogramacion;
    char *path_datos;
    uint32_t retardo_loader;
    char *path_reportes;
} t_configuracion_planificador;

extern t_configuracion_planificador configuracion;
extern t_config *config;

extern int socket_placa;
extern int socket_storage;

void inicializar_planificador(const char *ruta_config);
void finalizar_planificador(void);

uint32_t proximo_jid(void);

#endif