#ifndef CORE_EJECUCION_H_
#define CORE_EJECUCION_H_

#include <utils/base.h>
#include <utils/conexion.h>

void iniciar_ejecucion();
int esperar_jid();
void ciclo_instruccion();
void enviar_contexto_ejecucion();

extern uint32_t jid_actual;

#endif