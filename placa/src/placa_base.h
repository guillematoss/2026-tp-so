#ifndef PLACA_BASE_H_
#define PLACA_BASE_H_

#include <utils/base.h>
#include <utils/conexion.h>

extern t_config *config;

void inicializar_placa(const char *ruta_config);
void finalizar_placa(void);

#endif