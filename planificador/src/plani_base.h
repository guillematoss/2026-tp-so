#ifndef PLANI_BASE_H_
#define PLANI_BASE_H_

#include <utils/base.h>
#include <utils/conexion.h>

extern t_config *config;
extern int socket_placa;
extern int socket_storage;

void inicializar_planificador(const char *ruta_config);
void finalizar_planificador(void);

#endif