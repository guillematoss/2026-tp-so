#ifndef CORE_BASE_H_
#define CORE_BASE_H_

#include <utils/base.h>
#include <utils/conexion.h>
#include <utils/registros.h>
#include <utils/serializacion.h>

extern t_config *config; 
extern int id_core;
extern int socket_plani;
extern int socket_interrupt;
extern int socket_placa;

void inicializar_core();

#endif