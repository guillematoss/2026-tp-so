#ifndef CORE_BASE_H_
#define CORE_BASE_H_

#include <utils/base.h>
#include <utils/conexion.h>

extern t_config *config; 
extern int id_core;
extern int socket_plani;
extern int socket_placa;

void inicializar_core();

#endif