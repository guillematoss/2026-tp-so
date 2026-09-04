#ifndef PLANI_CONEXION_H_
#define PLANI_CONEXION_H_
#include "plani_base.h"

void conectar_con_modulos(void);
void escuchar_cores(void);

//~~~~~~~~ operaciones puntuales sobre la placa en si ~~~~~~~~~~~~~~~~~~~~~
bool solicitar_crear_job_en_placa(uint32_t jid, const char *archivo);

#endif